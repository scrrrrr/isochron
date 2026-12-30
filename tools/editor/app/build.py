#!/usr/bin/env python3
# isochron Editor – builds the editor into one self-contained HTML file: dist/isochron-editor.html
#
# Inlines ui-kit.css (with the fonts as base64), the fonts of the page's own <style>,
# ui-kit.js, model.js, link.js and app.js. The result runs from a double click (file://)
# and from any web server.
# Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
import base64
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent
SRC = ROOT / 'src'
OUT = ROOT / 'dist' / 'isochron-editor.html'


def font_url(m):
    data = (SRC / m.group(1)).read_bytes()
    return 'url(data:font/woff2;base64,' + base64.b64encode(data).decode() + ')'


def read(name):
    return (SRC / name).read_text(encoding='utf-8')


html = read('index.html')

# the kit's stylesheet with its fonts, in place of its <link>
css = re.sub(r'url\((fonts/[^)]+\.woff2)\)', font_url, read('ui-kit.css'))
html, n = re.subn(r'<link rel="stylesheet" href="ui-kit\.css"\s*/?>', lambda m: '<style>\n' + css + '</style>', html)
assert n == 1, 'the <link> of ui-kit.css was not found'
# the fonts of the page's own <style> (the logo)
html = re.sub(r'url\((fonts/[^)]+\.woff2)\)', font_url, html)

# the scripts, in place of their <script src>
for js in ('ui-kit.js', 'model.js', 'link.js', 'app.js'):
    code = read(js)
    assert '</script' not in code.lower(), js + ' must not contain a closing script tag'
    html, n = re.subn(rf'<script src="{re.escape(js)}"></script>', lambda m: '<script>\n' + code + '</script>', html)
    assert n == 1, f'the <script> of {js} was not found'

left = re.findall(r'(?:href|src)="(?!https?:|data:|#)[^"]+\.(?:css|js|woff2)"', html)
assert not left, 'not inlined: ' + ', '.join(left)
OUT.parent.mkdir(exist_ok=True)
OUT.write_text(html, encoding='utf-8')
print(OUT.relative_to(ROOT), f'{len(html) // 1024} KB')
