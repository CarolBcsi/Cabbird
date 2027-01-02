"""Reject development output, missing routes and unreviewed public assets."""
import json
from pathlib import Path
import sys
import subprocess

base = Path(sys.argv[1])
client = Path(__file__).resolve().parent/'dist'
for root in (base, client):
    if not root.is_dir():
        raise ValueError('Missing publication')
    for src in root.rglob('*'):
        parts = src.relative_to(root).parts
        if src.is_symlink() or any(p.startswith('.') or p == 'node_modules' for p in parts):
            raise ValueError('Invalid public path '+str(parts))
        if src.is_file() and src.suffix.lower() in (
            '.map', '.pem', '.crt', '.key', '.log', '.env', '.py', '.db', '.sql', '.zip', '.ogg', '.mp3'):
            raise ValueError('Unexpected file '+str(parts))
for name in ('index', 'about/index', 'posts/weekly/index', 'timeline/index', 'diary/index',
             'projects/index', 'devices/index', 'friends/index', 'albums/index', 'archive/index'):
    text = (base/(name+'.html')).read_text('utf8')
    if '蓝源日报' not in text or 'googletagmanager.com' in text:
        raise ValueError('Invalid theme or tracking in '+name)
for name in ('personal.mjs','team.mjs','supply.mjs','memory-plan.mjs','client.mjs','theme-text.mjs','catalog-text.mjs','lucian.mjs','lucian-shell.css','data-table.mjs','shadcn-LICENSE.txt','showcase-LICENSE.txt','icon-data.js','charts.js','leaflet.js','components.css'):
    if (client/name).stat().st_size < 100:
        raise ValueError('Missing UI asset '+name)
# Verify that the theme kept the filter and the rendered links in sync.
devices = (base/'devices/index.html').read_text('utf8')
if 'data-filter-attr="gear"' not in devices or '/js/filter-tabs-handler.js' not in devices:
    raise ValueError('Missing equipment filters')
for photo in json.loads((base/'images/albums/gear/info.json').read_bytes())['photos']:
    key = photo['id']
    if not key.isdecimal() or devices.count('entry='+key+'#entries') != 1:
        raise ValueError('Missing or duplicate equipment entry '+key)
# Run the exact promotion gate used on a live catalog refresh.
subprocess.run(['node','--input-type=module','-e',
                "import {projection} from './catalog.mjs'; await projection(process.argv[1], '0'.repeat(64))",
                str((base/'game').resolve())],
               cwd=Path(__file__).resolve().parent,check=True)
images = json.loads((base/'game/portraits/sources.json').read_bytes())
if len(images) < 480 or any(not (base/'game/portraits'/(i+'.webp')).is_file() for i in images):
    raise ValueError('Incomplete public game imagery')
print('Mizuki publication verified:', len(images), 'portraits')
