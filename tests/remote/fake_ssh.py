# A stand-in for "ssh me@devbox" running Claude Code there: the remote tests (tests/remote) take this python for an ssh
# (MOSS_TEST_SSH_EXE) and its "host" is a folder of the run's (FAKE_REMOTE_CFG, the config folder of a claude in
# /home/me/proj). moss's link runs the real remote script with a local sh (MOSS_TEST_SSH); MOSS_FAKE_FIND is where it
# looks for the claude in place of /proc: this writes it ("pid|config folder|folder") and takes it out when it ends.
# Otherwise it's claude_ui's fake claude: its screen as claude draws it, each line it hears a turn written to the
# session's transcript.
import atexit, glob, json, os, re, sys, threading, time
cfg = os.environ['FAKE_REMOTE_CFG']
sid = 'bbbbbbbb-0000-4000-8000-000000000001'
there = '/home/me/proj'
folder = os.path.join(cfg, 'projects', re.sub('[^A-Za-z0-9]', '-', there))
os.makedirs(folder, exist_ok=True)
os.makedirs(os.path.join(cfg, 'sessions'), exist_ok=True)
with open(os.path.join(cfg, 'sessions', '%d.json' % os.getpid()), 'w') as f:
    json.dump({'pid': os.getpid(), 'sessionId': sid, 'cwd': there}, f, separators=(',', ':'))
with open(os.path.join(cfg, '.claude.json'), 'w') as f:
    f.write('{\n  "oauthAccount": {\n    "emailAddress": "me@devbox.example",\n    "organizationName": "Devbox"\n  }\n}\n')
with open(os.path.join(cfg, '.credentials.json'), 'w') as f:
    f.write('{"claudeAiOauth":{"accessToken":"not-a-real-token","subscriptionType":"max"}}')
with open(os.path.join(folder, sid + '.jsonl'), 'w', encoding='utf-8') as f:
    for entry in [{'type': 'user', 'message': {'role': 'user', 'content': 'What runs on this box?'}},
                  {'type': 'assistant', 'message': {'role': 'assistant', 'model': 'claude-opus-5-5', 'content': [
                      {'type': 'text', 'text': 'A **Linux** box, seen from moss over SSH.'}]}}]:
        entry.update({'cwd': there, 'sessionId': sid, 'version': '2.1.400', 'timestamp': '2026-06-15T10:00:00.000Z'})
        f.write(json.dumps(entry, separators=(',', ':')) + '\n')
find = os.environ['MOSS_FAKE_FIND']
with open(find, 'w', newline='') as f:
    f.write('%d|%s|%s\n' % (os.getpid(), cfg.replace('\\', '/'), there))
atexit.register(lambda: os.remove(find) if os.path.exists(find) else None)
lock = threading.RLock()
said = ['fake-claude ready']
state = {'mode': False, 'status': '', 'asking': False, 'turn': 0, 'notice': False}

def draw():
    with lock:
        try:
            cols, rows = os.get_terminal_size()
        except OSError:
            cols, rows = 100, 30
        out = ['\x1b[?2026h\x1b[2J\x1b[H']
        top = said[-(rows - 8):]
        for k, line in enumerate(top):
            out.append('\x1b[%d;1H%s' % (k + 1, line[:cols - 1]))
        y = len(top) + 2
        if state['status']:
            out.append('\x1b[%d;1H%s' % (y, state['status']))
            y += 1
        rule = '─' * (cols - 2)
        if state['asking']:
            for line in [rule, ' Bash command', '   rm -rf build', ' Do you want to proceed?', ' ❯ 1. Yes', '   2. No', ' Esc to cancel']:
                out.append('\x1b[%d;1H%s' % (y, line))
                y += 1
        else:
            out.append('\x1b[%d;1H%s\x1b[%d;1H❯ \x1b[%d;1H%s' % (y, rule, y + 1, y + 2, rule))
            if state['mode']:
                out.append('\x1b[%d;1H  ⏵⏵ auto mode on (shift+tab to cycle)%s' % (y + 3, ' · esc to interrupt' if state['status'] else ''))
            if state['notice']:
                # a usage warning under the mode line, as claude shows one
                out.append('\x1b[%d;1H  You\'ve used 85%% of your weekly limit · resets Mon 9am\x1b[%d;1H  /upgrade to keep using Claude Code' % (y + 4, y + 5))
            out.append('\x1b[%d;3H' % (y + 1))
        out.append('\x1b[?2026l')
        sys.stdout.write(''.join(out))
        sys.stdout.flush()

def title(busy):
    sys.stdout.write('\x1b]0;%s fake claude\x07' % ('◐' if busy else '✳'))
    sys.stdout.flush()

def transcript():
    return os.path.join(folder, sid + '.jsonl')

def write(entry):
    path = transcript()
    if not path:
        return
    # dated against the headless clock (2026-06-15 12:00 UTC), a minute apart
    state['written'] = state.get('written', 0) + 1
    entry.update({'cwd': there, 'sessionId': sid, 'timestamp': '2026-06-15T11:%02d:00.000Z' % state['written']})
    with open(path, 'a', encoding='utf-8') as f:
        f.write(json.dumps(entry, separators=(',', ':')) + '\n')

def turn(text, n):
    # the prompt, a command claude runs (its result a moment later), then its reply
    with lock:
        title(True)
        state['status'] = '· Pondering… (esc to interrupt)'
        draw()
    write({'type': 'user', 'message': {'role': 'user', 'content': text}})
    time.sleep(0.8)
    write({'type': 'assistant', 'message': {'role': 'assistant', 'model': 'claude-opus-5-5', 'content': [
        {'type': 'tool_use', 'id': 'toolu_t%d' % n, 'name': 'Bash', 'input': {'command': 'echo turn %d' % n}}]}})
    with lock:
        said.append('● Bash(echo turn %d)' % n)
        draw()
    time.sleep(0.8)
    write({'type': 'user', 'message': {'role': 'user', 'content': [{'type': 'tool_result', 'tool_use_id': 'toolu_t%d' % n, 'content': 'turn %d' % n}]}})
    time.sleep(0.8)
    reply = 'You said **%s**. Here it is as code:\n\n```text\n%s\n```' % (text.replace('\n', ' / '), text)
    write({'type': 'assistant', 'message': {'role': 'assistant', 'model': 'claude-opus-5-5', 'content': [{'type': 'text', 'text': reply}]}})
    write({'type': 'system', 'subtype': 'turn_duration', 'durationMs': 2400})
    with lock:
        said.append('● You said %s.' % text.replace('\n', ' / '))
        state['status'] = ''
        title(False)
        draw()

def agent_turn():
    # a subagent in the background, as Claude Code 2.1 runs them: the Agent tool's result at once, the subagent's steps
    # written to <session>\subagents\agent-<id>.jsonl, its .meta.json naming the tool and, at the end, finished
    with lock:
        title(True)
        state['status'] = '· Delegating… (esc to interrupt)'
        draw()
    write({'type': 'user', 'message': {'role': 'user', 'content': 'agent'}})
    write({'type': 'assistant', 'message': {'role': 'assistant', 'model': 'claude-opus-5-5', 'content': [
        {'type': 'tool_use', 'id': 'toolu_ag', 'name': 'Agent', 'input': {'description': 'Look around', 'subagent_type': 'general-purpose', 'prompt': 'Look around the code'}}]}})
    write({'type': 'user', 'message': {'role': 'user', 'content': [{'type': 'tool_result', 'tool_use_id': 'toolu_ag', 'content': 'Async agent launched successfully.'}]}})
    folder = os.path.join(transcript()[:-6], 'subagents')
    os.makedirs(folder, exist_ok=True)
    meta = {'agentType': 'general-purpose', 'description': 'Look around', 'toolUseId': 'toolu_ag', 'requestShape': 'background'}
    with open(os.path.join(folder, 'agent-a1.meta.json'), 'w') as f:
        json.dump(meta, f, separators=(',', ':'))
    for name, key, value in [('Read', 'file_path', 'C:\\src\\parse.c'), ('Grep', 'pattern', 'add\\('), ('Bash', 'command', 'git log -3')]:
        time.sleep(0.6)
        with open(os.path.join(folder, 'agent-a1.jsonl'), 'a', encoding='utf-8') as f:
            f.write(json.dumps({'type': 'assistant', 'isSidechain': True, 'message': {'role': 'assistant', 'content': [
                {'type': 'tool_use', 'id': 'toolu_s' + name, 'name': name, 'input': {key: value}}]}}, separators=(',', ':')) + '\n')
    time.sleep(2.5)
    meta['finished'] = True
    with open(os.path.join(folder, 'agent-a1.meta.json'), 'w') as f:
        json.dump(meta, f, separators=(',', ':'))
    write({'type': 'assistant', 'message': {'role': 'assistant', 'model': 'claude-opus-5-5', 'content': [{'type': 'text', 'text': 'Looked around.'}]}})
    write({'type': 'system', 'subtype': 'turn_duration', 'durationMs': 6100})
    with lock:
        said.append('● Looked around.')
        state['status'] = ''
        title(False)
        draw()

def mode_line():
    # the mode line, drawn a moment later as claude does after the tab's size settles (its account line)
    with lock:
        state['mode'] = True
        draw()

title(False)
draw()
threading.Timer(2.0, mode_line).start()
pasting = []
for raw in sys.stdin:
    line = raw.rstrip('\r\n')
    # a paste's lines come as lines of their own, between its brackets
    if '\x1b[200~' in line and '\x1b[201~' not in line:
        pasting = [line.replace('\x1b[200~', '')]
        continue
    if pasting:
        if '\x1b[201~' not in line:
            pasting.append(line)
            continue
        pasting.append(line.replace('\x1b[201~', ''))
        line = '\n'.join(pasting)
        pasting = []
    line = line.replace('\x1b[200~', '').replace('\x1b[201~', '').strip()
    with lock:
        said.append('fake-claude heard: ' + line.replace('\n', ' / '))
        if state['asking']:
            state['asking'] = False
            draw()
            continue
        if line == 'ask':
            state['asking'] = True
            draw()
            continue
        if line == 'notice':
            state['notice'] = True
            draw()
            continue
        if line == 'agent':
            threading.Thread(target=agent_turn).start()
            continue
        draw()
    if line and not line.startswith('/'):
        state['turn'] += 1
        threading.Thread(target=turn, args=(line, state['turn'])).start()
