"""Builds whisker-fields.html, the laptop version. Run from the repo root after `make`, with emcc on the PATH."""
import base64, re, subprocess
b64 = lambda f: base64.b64encode(open(f, 'rb').read()).decode()
subprocess.check_call(['emcc', '-O2', '-Wall', '-Iweb/shim', '-Ibuild', '-Isource', '-sASYNCIFY', '-sASYNCIFY_STACK_SIZE=65536', '-sSINGLE_FILE',
    '-sENVIRONMENT=web', '-sFORCE_FILESYSTEM', '-sEXPORTED_RUNTIME_METHODS=callMain', '-sINITIAL_MEMORY=33554432',
    *[f'source/{f}.c' for f in ('main', 'game', 'logic', 'levels', 'make', 'audio', 'music')], 'web/shim.c', '-o', '/tmp/whisker.js'])
names = re.findall(r'#define sprites_(\w+)_idx (\d+)', open('build/sprites.h').read())
names.sort(key=lambda t: int(t[1]))
songs = re.findall(r'\{"[^"]+", "[^"]+", "([^"]+)", (?:true|false)\}', open('source/music.c').read())
page = open('web/page.html').read()
for k, v in (('@FONT@', b64('gfx/Fredoka-SemiBold.ttf')), ('@SPRITES@', '[' + ','.join('"' + b64(f'gfx/{n}.png') + '"' for n, _ in names) + ']'),
             ('@SONGS@', '[' + ','.join('"' + b64(f'romfs/music/{s}.opus') + '"' for s in songs) + ']'),
             ('@CODE@', open('/tmp/whisker.js').read().replace('</script', '<\\/script'))):
    page = page.replace(k, v)
open('dist/whisker-fields.html', 'w', encoding='utf-8').write(page)
