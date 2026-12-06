#!/usr/bin/env python3
"""Assemble a single-file instrument web app (index.html at the repo root).

Usage: python3 web/build.py <name>
Reads from web/: style.css, extra.css, neu.css, kit.js, body.html, app.js,
worklet.js, panel.jpg, <name>.wasm.
"""
import base64, json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
name = sys.argv[1]
def read(f, mode='r'):
    with open(os.path.join(HERE, f), mode) as fh:
        return fh.read()

panel = 'data:image/jpeg;base64,' + base64.b64encode(read('panel.jpg', 'rb')).decode()
wasm = base64.b64encode(read(name + '.wasm', 'rb')).decode()
style = read('style.css').replace('__PANEL__', panel) + read('extra.css') + read('neu.css')
app = (read('app.js')
       .replace('/*@KIT*/', read('kit.js'))
       .replace("'__WASM__'", "'" + wasm + "'")
       .replace('__WORKLET__', json.dumps(read('worklet.js'))))
title = name[0].upper() + name[1:]
html = ('<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
        '<meta name="viewport" content="width=device-width, initial-scale=1">\n'
        '<title>' + title + '</title>\n<style>\n' + style + '\n</style>\n</head>\n<body>\n'
        + read('body.html') + '<script>\n' + app + '\n</script>\n</body>\n</html>\n')
out = os.path.normpath(os.path.join(HERE, '..', 'index.html'))
with open(out, 'w') as fh:
    fh.write(html)
print('wrote', out, len(html), 'bytes')
