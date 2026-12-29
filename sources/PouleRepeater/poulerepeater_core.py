#!/usr/bin/env python3
# Copyright (C) 2009 Yannick Le Roux.
# This file is part of BellePoule.
#
#   BellePoule is free software: you can redistribute it and/or modify
#   it under the terms of the GNU General Public License as published by
#   the Free Software Foundation, either version 3 of the License, or
#   (at your option) any later version.
#
#   BellePoule is distributed in the hope that it will be useful,
#   but WITHOUT ANY WARRANTY; without even the implied warranty of
#   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#   GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#   along with BellePoule.  If not, see <http://www.gnu.org/licenses/>.

"""Partie commune de PouleRepeater : protocole SmartPoule, chiffrement, TLS et serveur HTTP."""

import base64
import datetime
import ipaddress
import os
import secrets
import socket
import re
import ssl
import string
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

from cryptography import x509
from cryptography.x509.oid import NameOID
from cryptography.hazmat.primitives import hashes, padding, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

__version__ = '1.0.0'
PORT_RANGE = range(35830, 35840)
DEFAULT_COLOR = '#93a24c'
BACKGROUND = '#333333'
DEFAULT_DURATION = 3 * 60


def user_config_dir():
    """Équivalent de g_get_user_config_dir() sans dépendre de GLib."""
    if sys.platform == 'win32':
        return Path(
            os.environ.get('APPDATA') or Path.home() / 'AppData' / 'Roaming'
        )

    return Path(os.environ.get('XDG_CONFIG_HOME') or Path.home() / '.config')


CONFIG_DIR = user_config_dir() / 'PouleRepeater'


# --------------------------------------------------------------------------------
def is_newer(published, current=__version__):
    """Vrai si la version publiée par BellePoule est plus récente que la version courante."""
    def key(text):
        return tuple(int(n) for n in re.findall(r'\d+', text))

    return bool(published) and key(published) > key(current)


# --------------------------------------------------------------------------------
def parse_message(text):
    """Format '[Header]\\nk=v\\n\\n[Body]\\nk=v' partagé avec BellePoule."""
    sections = {'Header': {}, 'Body': {}}
    current = None

    for line in text.replace('\r', '').split('\n'):
        if line.startswith('[') and line.endswith(']'):
            current = sections.get(line[1:-1])
        elif current is not None and '=' in line:
            key, value = line.split('=', 1)
            current[key] = value

    return sections['Header'].get('name'), sections['Body']


# --------------------------------------------------------------------------------
def decrypt(cipher_b64, iv_b64, key):
    """AES-256-CBC / PKCS7 / base64, compatible avec Net::Cryptor."""
    decryptor = Cipher(
        algorithms.AES(key.encode()), modes.CBC(base64.b64decode(iv_b64))
    ).decryptor()
    padded = (
        decryptor.update(base64.b64decode(cipher_b64)) + decryptor.finalize()
    )
    unpadder = padding.PKCS7(128).unpadder()

    # BellePoule chiffre aussi le zéro terminal
    return (unpadder.update(padded) + unpadder.finalize()).decode().rstrip('\0')


# --------------------------------------------------------------------------------
def generate_key():
    alphabet = string.ascii_letters + string.digits

    return ''.join(secrets.choice(alphabet) for _ in range(256 // 8))


# --------------------------------------------------------------------------------
def local_ip():
    probe = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

    try:
        probe.connect(('10.255.255.255', 1))
        return probe.getsockname()[0]
    except OSError:
        return '127.0.0.1'
    finally:
        probe.close()


# --------------------------------------------------------------------------------
def ensure_certificate(ip):
    """Certificat auto-signé valable pour l'adresse IP annoncée (recréé si elle change).

    SmartPoule est servi en HTTPS : le navigateur refuse d'envoyer vers un PouleRepeater en HTTP.
    """
    directory = CONFIG_DIR
    cert_path = directory / 'https_cert.pem'
    key_path = directory / 'https_key.pem'
    addresses = {ipaddress.ip_address(ip), ipaddress.ip_address('127.0.0.1')}

    if cert_path.exists() and key_path.exists():
        try:
            cert = x509.load_pem_x509_certificate(cert_path.read_bytes())
            san = cert.extensions.get_extension_for_class(
                x509.SubjectAlternativeName
            ).value

            utc = datetime.timezone.utc
            expiry = getattr(
                cert, 'not_valid_after_utc', None
            ) or cert.not_valid_after.replace(tzinfo=utc)

            if addresses <= set(
                san.get_values_for_type(x509.IPAddress)
            ) and expiry > datetime.datetime.now(utc):
                return str(cert_path), str(key_path)
        except (ValueError, x509.ExtensionNotFound):
            pass

    key = ec.generate_private_key(ec.SECP256R1())
    name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, 'PouleRepeater')])
    now = datetime.datetime.now(datetime.timezone.utc)
    cert = (
        x509.CertificateBuilder()
        .subject_name(name)
        .issuer_name(name)
        .public_key(key.public_key())
        .serial_number(x509.random_serial_number())
        .not_valid_before(now - datetime.timedelta(days=1))
        .not_valid_after(now + datetime.timedelta(days=800))
        .add_extension(
            x509.SubjectAlternativeName(
                [
                    x509.IPAddress(address)
                    for address in sorted(addresses, key=str)
                ]
                + [x509.DNSName('localhost')]
            ),
            critical=False,
        )
        .sign(key, hashes.SHA256())
    )

    directory.mkdir(parents=True, exist_ok=True)
    key_path.write_bytes(
        key.private_bytes(
            serialization.Encoding.PEM,
            serialization.PrivateFormat.PKCS8,
            serialization.NoEncryption(),
        )
    )
    key_path.chmod(0o600)
    cert_path.write_bytes(cert.public_bytes(serialization.Encoding.PEM))

    return str(cert_path), str(key_path)


# --------------------------------------------------------------------------------
class Receiver:
    """Serveur HTTP recevant les messages chiffrés de SmartPoule."""

    def __init__(self, port, get_key, events, tls_files=None):
        receiver = self

        class Handler(BaseHTTPRequestHandler):
            def do_GET(self):
                # Permet d'accepter le certificat depuis le navigateur du téléphone
                body = 'PouleRepeater: certificat accepté, vous pouvez retourner dans SmartPoule.'.encode()

                self.send_response(200)
                self.send_header('Content-Type', 'text/plain; charset=utf-8')
                self.send_header('Content-Length', str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            def do_OPTIONS(self):
                self.send_response(204)
                self.send_header('Access-Control-Allow-Origin', '*')
                self.send_header(
                    'Access-Control-Allow-Methods', 'POST, PUT, OPTIONS'
                )
                self.send_header(
                    'Access-Control-Allow-Headers', 'IV, Content-Type'
                )
                self.send_header('Access-Control-Allow-Private-Network', 'true')
                self.end_headers()

            def do_POST(self):
                length = int(self.headers.get('Content-Length', 0))
                body = self.rfile.read(length).decode()

                try:
                    text = decrypt(body, self.headers['IV'], receiver.get_key())
                    receiver.events.put(parse_message(text))
                    status = 200
                except Exception as error:
                    print(f'[PouleRepeater] message rejeté: {error}')
                    status = 400

                self.send_response(status)
                self.send_header('Access-Control-Allow-Origin', '*')
                self.send_header('Content-Length', '0')
                self.end_headers()

            do_PUT = do_POST

            def log_message(self, *args):
                pass

        self.get_key = get_key
        self.events = events
        self.server = ThreadingHTTPServer(('', port), Handler)

        if tls_files:
            context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            context.load_cert_chain(*tls_files)
            self.server.socket = context.wrap_socket(
                self.server.socket, server_side=True
            )

        threading.Thread(target=self.server.serve_forever, daemon=True).start()


# --------------------------------------------------------------------------------
def claim_port(preferred=None):
    if preferred:
        return preferred

    for port in PORT_RANGE:
        with socket.socket() as probe:
            try:
                probe.bind(('', port))
                return port
            except OSError:
                continue

    raise SystemExit('Aucun port libre dans la plage 35830-35839')
