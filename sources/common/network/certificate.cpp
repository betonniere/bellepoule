// Copyright (C) 2009 Yannick Le Roux.
// This file is part of BellePoule.
//
//   BellePoule is free software: you can redistribute it and/or modify
//   it under the terms of the GNU General Public License as published by
//   the Free Software Foundation, either version 3 of the License, or
//   (at your option) any later version.
//
//   BellePoule is distributed in the hope that it will be useful,
//   but WITHOUT ANY WARRANTY; without even the implied warranty of
//   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//   GNU General Public License for more details.
//
//   You should have received a copy of the GNU General Public License
//   along with BellePoule.  If not, see <http://www.gnu.org/licenses/>.

#include <time.h>
#include <glib/gstdio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509v3.h>

#include "certificate.hpp"

namespace Net
{
  // --------------------------------------------------------------------------------
  gboolean Certificate::Ensure (const gchar  *ip_address,
                                gchar       **cert_path,
                                gchar       **key_path)
  {
    gchar    *directory = g_build_filename (g_get_user_config_dir (), "BellePoule", nullptr);
    gboolean  ok        = TRUE;

    g_mkdir_with_parents (directory, 0700);

    *cert_path = g_build_filename (directory, "https_cert.pem", nullptr);
    *key_path  = g_build_filename (directory, "https_key.pem",  nullptr);

    if (   (g_file_test (*cert_path, G_FILE_TEST_IS_REGULAR) == FALSE)
        || (g_file_test (*key_path,  G_FILE_TEST_IS_REGULAR) == FALSE))
    {
      gchar *cert_pem = nullptr;
      gchar *key_pem  = nullptr;

      ok = Create (ip_address, &cert_pem, &key_pem);
      if (ok)
      {
        ok = g_file_set_contents (*cert_path, cert_pem, -1, nullptr)
          && g_file_set_contents (*key_path,  key_pem,  -1, nullptr);
        g_chmod (*key_path, 0600);
      }

      g_free (cert_pem);
      g_free (key_pem);
    }

    if (ok == FALSE)
    {
      g_free (*cert_path);
      g_free (*key_path);
      *cert_path = nullptr;
      *key_path  = nullptr;
    }

    g_free (directory);

    return ok;
  }

  // --------------------------------------------------------------------------------
  gboolean Certificate::Create (const gchar  *ip_address,
                                gchar       **cert_pem,
                                gchar       **key_pem)
  {
    EVP_PKEY     *pkey = nullptr;
    EVP_PKEY_CTX *ctx  = EVP_PKEY_CTX_new_id (EVP_PKEY_EC, nullptr);
    X509         *x509 = X509_new ();
    gboolean      ok   = FALSE;

    if (ctx &&
        (EVP_PKEY_keygen_init (ctx) > 0) &&
        (EVP_PKEY_CTX_set_ec_paramgen_curve_nid (ctx, NID_X9_62_prime256v1) > 0) &&
        (EVP_PKEY_keygen (ctx, &pkey) > 0))
    {
      gchar     *san  = g_strdup_printf ("DNS:localhost,DNS:%s,DNS:%s.local,IP:%s",
                                         g_get_host_name (),
                                         g_get_host_name (),
                                         ip_address);
      X509_NAME *name = (X509_NAME *) X509_get_subject_name (x509);

      X509_set_version (x509, 2);
      ASN1_INTEGER_set (X509_get_serialNumber (x509), (long) time (nullptr));
      X509_gmtime_adj (X509_getm_notBefore (x509), -86400L);
      X509_gmtime_adj (X509_getm_notAfter  (x509), 3650L * 86400L);
      X509_set_pubkey (x509, pkey);

      X509_NAME_add_entry_by_txt (name, "CN", MBSTRING_ASC, (const unsigned char *) "BellePoule", -1, -1, 0);
      X509_set_issuer_name (x509, name);

      {
        X509V3_CTX      v3;
        X509_EXTENSION *extension;

        X509V3_set_ctx_nodb (&v3);
        X509V3_set_ctx (&v3, x509, x509, nullptr, nullptr, 0);

        extension = X509V3_EXT_conf_nid (nullptr, &v3, NID_subject_alt_name, san);
        if (extension)
        {
          X509_add_ext (x509, extension, -1);
          X509_EXTENSION_free (extension);
        }
      }

      if (X509_sign (x509, pkey, EVP_sha256 ()) > 0)
      {
        BIO  *key_bio  = BIO_new (BIO_s_mem ());
        BIO  *cert_bio = BIO_new (BIO_s_mem ());
        char *data;
        long  length;

        PEM_write_bio_PrivateKey (key_bio, pkey, nullptr, nullptr, 0, nullptr, nullptr);
        PEM_write_bio_X509 (cert_bio, x509);

        length    = BIO_get_mem_data (key_bio, &data);
        *key_pem  = g_strndup (data, length);
        length    = BIO_get_mem_data (cert_bio, &data);
        *cert_pem = g_strndup (data, length);

        BIO_free (key_bio);
        BIO_free (cert_bio);
        ok = TRUE;
      }

      g_free (san);
    }

    EVP_PKEY_free (pkey);
    EVP_PKEY_CTX_free (ctx);
    X509_free (x509);

    return ok;
  }
}
