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

"""Afficheur de match PouleRepeater.
qrcode et cryptography sont nécessaires.
"""

import argparse
import queue
import time
import tkinter
import tkinter.font

import qrcode

from poulerepeater_core import (
    BACKGROUND,
    DEFAULT_COLOR,
    DEFAULT_DURATION,
    ensure_certificate,
    generate_key,
    is_newer,
    local_ip,
    Receiver,
    claim_port,
)

TIMER_COLOR = '#ffb000'
RED_COLOR = '#ff3b3b'
GREEN_COLOR = '#3bff3b'

SEGMENTS = {
    '0': 'abcdef',
    '1': 'bc',
    '2': 'abdeg',
    '3': 'abcdg',
    '4': 'bcfg',
    '5': 'acdfg',
    '6': 'acdefg',
    '7': 'abc',
    '8': 'abcdefg',
    '9': 'abcdfg',
    '-': 'g',
}
DIGIT_WIDTH = 0.52  # en proportion de la hauteur
COLON_WIDTH = 0.25
SPACING = 0.17
THICKNESS = 0.085


# --------------------------------------------------------------------------------
def dim(color, ratio=0.1):
    """Segment éteint : la couleur allumée très atténuée sur le fond."""

    def mix(offset):
        lit = int(color[offset : offset + 2], 16)
        back = int(BACKGROUND[offset : offset + 2], 16)

        return int(back + (lit - back) * ratio)

    return f'#{mix(1):02x}{mix(3):02x}{mix(5):02x}'


# --------------------------------------------------------------------------------
class Screen:
    """Fenêtre unique : tout est dessiné dans un Canvas, proportionnellement à sa taille."""

    def __init__(self, args):
        self.args = args
        self.strip_id = args.strip
        self.key = generate_key()
        self.events = queue.Queue()

        self.color = DEFAULT_COLOR
        self.title = ''
        self.names = {'red': '', 'green': ''}
        self.scores = {'red': '', 'green': ''}
        self.remaining = 0.0
        self.remaining_at_start = 0.0
        self.running_since = None
        self.qr_matrix = None
        self.drawn = None
        self.update_version = None

        self.port = claim_port(args.port)
        self.ip = args.ip or local_ip()
        tls_files = ensure_certificate(self.ip)
        self.receiver = Receiver(
            self.port, lambda: self.key, self.events, tls_files
        )

        self.root = tkinter.Tk()
        self.root.title('PouleRepeater')
        self.root.configure(background=BACKGROUND)
        self.family = tkinter.font.nametofont('TkDefaultFont').actual('family')
        self.fonts = {}

        self.canvas = tkinter.Canvas(
            self.root, background=BACKGROUND, highlightthickness=0
        )
        self.canvas.pack(fill='both', expand=True)
        self.canvas.bind('<Configure>', lambda event: self.redraw())

        self.root.bind('<Escape>', lambda event: self.set_fullscreen(False))
        self.root.bind(
            '<F11>',
            lambda event: self.set_fullscreen(
                not self.root.attributes('-fullscreen')
            ),
        )
        self.root.bind('<Return>', lambda event: self.toggle_code())
        self.root.bind('<KP_Enter>', lambda event: self.toggle_code())
        for key in ('plus', 'KP_Add'):
            self.root.bind(f'<{key}>', lambda event: self.change_strip(1))
        for key in ('minus', 'KP_Subtract'):
            self.root.bind(f'<{key}>', lambda event: self.change_strip(-1))
        self.root.bind('<Control-q>', lambda event: self.root.destroy())

        if args.windowed:
            self.root.geometry('1024x600')
        else:
            self.set_fullscreen(True)

        self.reset_display()
        self.poll()
        self.tick()

    # ----------------------------------------------------------------------------
    def set_fullscreen(self, fullscreen):
        self.root.attributes('-fullscreen', fullscreen)

    # ----------------------------------------------------------------------------
    def font(self, pixels, bold=True):
        pixels = max(int(pixels), 6)
        key = (pixels, bold)

        if key not in self.fonts:
            self.fonts[key] = tkinter.font.Font(
                family=self.family,
                size=-pixels,
                weight='bold' if bold else 'normal',
            )

        return self.fonts[key]

    # ----------------------------------------------------------------------------
    def fitted_font(self, text, pixels, available):
        """Réduit la police jusqu'à ce que le texte tienne dans la largeur disponible."""
        while pixels > 8 and self.font(pixels).measure(text) > available:
            pixels *= 0.93

        return self.font(pixels)

    # ----------------------------------------------------------------------------
    def reset_display(self):
        self.color = DEFAULT_COLOR
        self.title = ''
        self.names = {'red': '', 'green': ''}
        self.scores = {'red': '', 'green': ''}
        self.remaining = 0
        self.running_since = None
        self.redraw()

    # ----------------------------------------------------------------------------
    def timer_text(self):
        total = max(int(self.remaining), 0)

        return f'{total // 60:02d}:{total % 60:02d}'

    # ----------------------------------------------------------------------------
    def set_timer(self, seconds):
        if seconds:
            self.remaining = float(seconds)

    # ----------------------------------------------------------------------------
    def set_timer_state(self, state):
        if state == 'RUNNING':
            self.running_since = time.monotonic()
            self.remaining_at_start = self.remaining
        elif state:
            self.running_since = None

    # ----------------------------------------------------------------------------
    def tick(self):
        if self.running_since is not None:
            elapsed = time.monotonic() - self.running_since
            self.remaining = max(self.remaining_at_start - elapsed, 0)

        self.redraw()
        self.root.after(100, self.tick)

    # ----------------------------------------------------------------------------
    def poll(self):
        try:
            while True:
                self.on_message(*self.events.get_nowait())
        except queue.Empty:
            pass

        self.root.after(50, self.poll)

    # ----------------------------------------------------------------------------
    def on_message(self, name, body):
        if name == 'SmartPoule::RefereeHandshake':
            published = body.get('poulerepeater-version', '')
            self.update_version = published if is_newer(published) else None
            self.hide_code()
            self.reset_display()
            self.set_timer(DEFAULT_DURATION)
            self.scores = {'red': '0', 'green': '0'}

        elif name == 'SmartPoule::Score':
            self.color = body.get('competition-color', self.color)
            self.title = body.get('competition-name', self.title)

            for side in ('red', 'green'):
                self.names[side] = body.get(f'{side}-fencer', self.names[side])
                self.scores[side] = body.get(f'{side}-score', self.scores[side])

        elif name == 'SmartPoule::Timer':
            self.set_timer(int(body.get('value', 0)))
            self.set_timer_state(body.get('state'))

        self.redraw()

    # ----------------------------------------------------------------------------
    def code_text(self):
        wifi = f'[{self.args.wifi}]' if self.args.wifi else ''

        return f'{wifi}{self.ip}:{self.port}-Piste-{self.strip_id}-{self.key}'

    # ----------------------------------------------------------------------------
    def show_code(self):
        self.key = generate_key()

        code = qrcode.QRCode(
            box_size=1,
            border=4,
            error_correction=qrcode.constants.ERROR_CORRECT_L,
        )
        code.add_data(self.code_text())
        code.make(fit=True)
        self.qr_matrix = code.get_matrix()
        self.redraw()

    # ----------------------------------------------------------------------------
    def hide_code(self):
        self.qr_matrix = None
        self.redraw()

    # ----------------------------------------------------------------------------
    def toggle_code(self):
        if self.qr_matrix:
            self.hide_code()
        else:
            self.show_code()

    # ----------------------------------------------------------------------------
    def change_strip(self, step):
        self.strip_id = max(self.strip_id + step, 1)

        if self.qr_matrix:
            self.show_code()
        else:
            self.redraw()

    # ----------------------------------------------------------------------------
    def redraw(self):
        width = self.canvas.winfo_width()
        height = self.canvas.winfo_height()
        state = (
            width,
            height,
            self.color,
            self.title,
            self.strip_id,
            tuple(self.names.values()),
            tuple(self.scores.values()),
            self.timer_text(),
            id(self.qr_matrix),
            self.update_version,
        )

        if width < 50 or state == self.drawn:
            return

        self.drawn = state
        canvas = self.canvas
        canvas.delete('all')

        # Bandeau : titre au centre, piste dans le coin
        band = height * 0.15
        canvas.create_rectangle(0, 0, width, band, fill=self.color, outline='')

        strip = f'Piste {self.strip_id:02d}'
        strip_font = self.font(height * 0.05)
        canvas.create_text(
            width * 0.016,
            band / 2,
            text=strip,
            anchor='w',
            font=strip_font,
            fill='black',
        )

        reserved = 2 * (strip_font.measure(strip) + width * 0.03)
        canvas.create_text(
            width / 2,
            band / 2,
            text=self.title,
            font=self.fitted_font(self.title, height * 0.075, width - reserved),
            fill='black',
        )

        # Noms : les deux tireurs gardent la même taille
        column = width / 2
        name_pixels = min(
            abs(
                self.fitted_font(text, height * 0.065, column - 30).cget('size')
            )
            for text in self.names.values()
        )
        name_font = self.font(name_pixels)

        for side, center in (('red', column / 2), ('green', column * 1.5)):
            canvas.create_text(
                center,
                height * 0.235,
                text=self.names[side],
                font=name_font,
                fill='white',
            )

            self.draw_text(
                self.scores[side],
                RED_COLOR if side == 'red' else GREEN_COLOR,
                center,
                height * 0.29,
                column,
                height * 0.47,
            )

        self.draw_text(
            self.timer_text(),
            TIMER_COLOR,
            width / 2,
            height * 0.80,
            width / 2,
            height * 0.19,
        )

        if self.update_version:
            canvas.create_text(
                width * 0.01,
                height * 0.99,
                anchor='sw',
                fill='#aaaaaa',
                font=self.font(max(10, int(height * 0.03)), bold=False),
                text=f'Nouvelle version disponible : {self.update_version}',
            )

        if self.qr_matrix:
            self.draw_code(width, height)

    # ----------------------------------------------------------------------------
    def draw_code(self, width, height):
        matrix = self.qr_matrix
        cell = max(
            int(height / 3 / 49), 1
        )  # même module qu'avec GTK : ~1/3 de la hauteur
        size = cell * len(matrix)
        x0 = (width - size) / 2
        y0 = (height - size) / 2

        self.canvas.create_rectangle(
            x0, y0, x0 + size, y0 + size, fill='white', outline=''
        )

        for row_index, row in enumerate(matrix):
            column = 0

            while column < len(row):
                if row[column]:
                    start = column

                    while column < len(row) and row[column]:
                        column += 1

                    self.canvas.create_rectangle(
                        x0 + start * cell,
                        y0 + row_index * cell,
                        x0 + column * cell,
                        y0 + (row_index + 1) * cell,
                        fill='black',
                        outline='',
                    )
                else:
                    column += 1

    # ----------------------------------------------------------------------------
    def draw_text(self, text, color, center_x, top, width, height):
        """Affichage 7 segments centré dans le rectangle (center_x, top, width, height)."""
        chars = list(text) or [' ']
        widths = [COLON_WIDTH if c == ':' else DIGIT_WIDTH for c in chars]
        total = sum(widths) + SPACING * (len(chars) - 1)
        digit_height = min(height * 0.9, width * 0.95 / total)
        x = center_x - total * digit_height / 2
        y = top + (height - digit_height) / 2

        for char, char_width in zip(chars, widths):
            if char == ':':
                self.draw_colon(x, y, digit_height, color)
            else:
                self.draw_digit(
                    x,
                    y,
                    char_width * digit_height,
                    digit_height,
                    SEGMENTS.get(char, ''),
                    color,
                )
            x += (char_width + SPACING) * digit_height

    # ----------------------------------------------------------------------------
    def draw_colon(self, x, y, height, color):
        size = height * THICKNESS
        cx = x + height * COLON_WIDTH / 2

        for cy in (y + height * 0.32, y + height * 0.68):
            self.canvas.create_rectangle(
                cx - size / 2,
                cy - size / 2,
                cx + size / 2,
                cy + size / 2,
                fill=color,
                outline='',
            )

    # ----------------------------------------------------------------------------
    def draw_digit(self, x, y, w, h, lit, color):
        t = h * THICKNESS
        gap = t * 0.3
        half = t / 2

        def horizontal(yc):
            x0, x1 = x + half + gap, x + w - half - gap

            return [
                x0,
                yc,
                x0 + half,
                yc - half,
                x1 - half,
                yc - half,
                x1,
                yc,
                x1 - half,
                yc + half,
                x0 + half,
                yc + half,
            ]

        def vertical(xc, y0, y1):
            y0, y1 = y0 + half + gap, y1 - half - gap

            return [
                xc,
                y0,
                xc + half,
                y0 + half,
                xc + half,
                y1 - half,
                xc,
                y1,
                xc - half,
                y1 - half,
                xc - half,
                y0 + half,
            ]

        top, mid, bottom = y + half, y + h / 2, y + h - half
        left, right = x + half, x + w - half
        shapes = {
            'a': horizontal(top),
            'g': horizontal(mid),
            'd': horizontal(bottom),
            'f': vertical(left, top, mid),
            'b': vertical(right, top, mid),
            'e': vertical(left, mid, bottom),
            'c': vertical(right, mid, bottom),
        }

        for name, points in shapes.items():
            self.canvas.create_polygon(
                points, fill=color if name in lit else dim(color), outline=''
            )


# --------------------------------------------------------------------------------
def main():
    parser = argparse.ArgumentParser(
        description='Afficheur de match PouleRepeater (Tkinter)'
    )
    parser.add_argument('--strip', type=int, default=1, help='numéro de piste')
    parser.add_argument('--ip', help='adresse IP annoncée dans le QR code')
    parser.add_argument(
        '--port',
        type=int,
        help='port HTTP (défaut: premier libre à partir de 35830)',
    )
    parser.add_argument(
        '--wifi', help='réseau à inclure dans le QR code: ssid-WPA-motdepasse'
    )
    parser.add_argument(
        '--windowed', action='store_true', help='ne pas démarrer en plein écran'
    )
    args = parser.parse_args()

    Screen(args).root.mainloop()


if __name__ == '__main__':
    main()
