"""Builds the Universal-Updater store file. Usage: unistore.py <base URL of the repo's raw files> <version> <revision>"""
import datetime, json, os, subprocess, sys
base, version, rev = sys.argv[1].rstrip('/'), sys.argv[2], int(sys.argv[3])
size = lambda f: f'{os.path.getsize("dist/" + f) // 1024} KiB'
get = lambda f, o: {'type': 'downloadFile', 'file': f'{base}/dist/{f}', 'output': o}
open('unistore/icons.t3s', 'w').write('--atlas -f rgba8888 -z auto\n../app/icon.png\n')
subprocess.check_call(['tex3ds', '-i', 'unistore/icons.t3s', '-o', 'unistore/whisker-fields.t3x'])
os.remove('unistore/icons.t3s')
store = {
    'storeInfo': {
        'title': 'Whisker Fields', 'author': 'Aidan', 'description': 'Cat logic puzzles with no guessing',
        'file': 'whisker-fields.unistore', 'url': f'{base}/unistore/whisker-fields.unistore',
        'sheet': 'whisker-fields.t3x', 'sheetURL': f'{base}/unistore/whisker-fields.t3x',
        'bg_index': -1, 'bg_sheet': -1, 'revision': rev, 'version': 3},
    'storeContent': [{
        'info': {
            'title': 'Whisker Fields', 'author': 'Aidan', 'version': version, 'category': ['game'], 'console': ['3DS'],
            'description': 'One cat for every color, row and column, and no two cats may touch. 300 levels plus an endless timed mode, all solvable by logic.',
            'license': '', 'icon_index': 0, 'sheet_index': 0, 'title_ids': [0xFCA75], 'llm_generation': 'yes',
            'last_updated': datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%d at %H:%M (UTC)'),
            'installed_files': ['%3DSX%/whisker-fields.3dsx'], 'screenshots': []},
        'whisker-fields.cia': {'size': size('whisker-fields.cia'), 'script': [
            get('whisker-fields.cia', '/whisker-fields.cia'),
            {'type': 'installCia', 'file': '/whisker-fields.cia'}, {'type': 'deleteFile', 'file': '/whisker-fields.cia'}]},
        'whisker-fields.3dsx': {'size': size('whisker-fields.3dsx'), 'script': [get('whisker-fields.3dsx', '%3DSX%/whisker-fields.3dsx')]},
    }]}
json.dump(store, open('unistore/whisker-fields.unistore', 'w'), indent=1)
