# The canary's throwaway Claude Code config: the user's login copied (never printed), the work folder trusted, Claude
# Code's voice on and its renderer as the user has it. Arg: the work folder.
import json, os, shutil, sys
work = sys.argv[1]
cfg = os.path.join(work, 'cfg')
os.makedirs(os.path.join(work, 'out'), exist_ok=True)
os.makedirs(cfg, exist_ok=True)
work = os.path.realpath(work)   # the long path (TEMP is often an 8.3 one): claude's trust is by the long one
cfg = os.path.join(work, 'cfg')
home = os.path.expanduser('~')
shutil.copyfile(os.path.join(home, '.claude', '.credentials.json'), os.path.join(cfg, '.credentials.json'))
g = json.load(open(os.path.join(home, '.claude.json'), encoding='utf-8'))
keep = {k: v for k, v in g.items() if k not in ('projects', 'mcpServers')}
keep['projects'] = {work.replace('\\', '/'): {'hasTrustDialogAccepted': True, 'allowedTools': []}}
keep['autoUpdates'] = False
json.dump(keep, open(os.path.join(cfg, '.claude.json'), 'w', encoding='utf-8'), indent=2)
settings = {'voice': {'enabled': True, 'mode': 'hold'}}
try:
    mine = json.load(open(os.path.join(home, '.claude', 'settings.json'), encoding='utf-8'))
    if 'tui' in mine:
        settings['tui'] = mine['tui']
except (OSError, ValueError):
    pass
json.dump(settings, open(os.path.join(cfg, 'settings.json'), 'w', encoding='utf-8'))
open(os.path.join(work, 'accounts.txt'), 'w').close()
print('renderer: %s' % settings.get('tui', 'default'))
