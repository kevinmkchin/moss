#!/bin/sh
# The canary: real Claude Code (Haiku, the user's login in a throwaway config) driven through moss, to find out at once
# when a Claude Code update breaks something moss reads off its screen or transcript. It costs tokens, so it isn't in
# run_all.sh: run it after Claude Code updates (`claude --version` changed):
#   sh tests/canary/run.sh
# claude runs in default permission mode (a command that changes something asks first: the card it checks; auto mode
# also asks to be taught about the machine after a first turn, which takes the next prompt).
# The throwaway folder (config, login copy, sessions) is deleted at the end, whatever happened.
cd "$(dirname "$0")" || exit 1
Root="$(cd .. && cd .. && pwd)"
Claude="$(command -v claude)"
[ -n "$Claude" ] || { echo "canary: claude isn't on PATH"; exit 1; }
Version="$("$Claude" --version 2>/dev/null | head -1)"
# the long path (TEMP is often an 8.3 one): claude trusts folders by their long path
Work="$(python -I -c "import os, sys; print(os.path.realpath(sys.argv[1]))" "$(cygpath -w "${TEMP:-/tmp}")")\\moss-canary"
rm -rf "$Work"
python -I setup.py "$Work" || exit 1
cp canary.txt "$Work/"
mkdir -p out && rm -rf out/*
(cd "$Work" && CLAUDE_CONFIG_DIR="$Work\\cfg" MOSS_ACCOUNTS_FILE="$Work\\accounts.txt" \
    MOSS_CLAUDE="\"$(cygpath -w "$Claude")\" --model haiku --permission-mode default" \
    timeout 600 "$Root/build/moss.exe" --headless --size 1280x800 --script canary.txt > out/log.txt 2>&1)
Code=$?
cp "$Work"/out/* out/ 2>/dev/null
rm -rf "$Work"
# --- what failed, as the assumption it tests (the first is the one to look at: the rest may follow from it) ---
Failed=0
grep -a "wait[a-z]*: timed out" out/log.txt | sed 's/^\[[0-9]*\] //' | while read -r Line; do
    case "$Line" in
        *"(chat prompt)"*)      Why="its prompt box isn't recognised (ClaudePromptBox: rules, the ❯ line, the mode line), or claude waits on a question at its start (see out/turn_varies.png)";;
        *"(claude model)"*)     Why="no account line (the scan: sessions\\<pid>.json, .claude.json, the transcript's model)";;
        *"(chat status)"*)      Why="its working state isn't seen (ClaudeWorking: the title's spinner, \"esc to interrupt\")";;
        *"(chat question)"*|*"(chat choice 1)"*) Why="its permission question isn't read (ClaudeDialog: numbered rows, the ❯ mark, a rule over them)";;
        *"(tool Bash*)"*)       Why="the transcript's tool_use / tool_result lines aren't read (ReadHistoryMore)";;
        *"(tool Summary*)"*)    Why="the compact summary isn't recognised (\"This session is being continued...\")";;
        *"(chat voice Listening*)"*) Why="its voice mode isn't seen starting (\"listening\" near its box while Space is held)";;
        *"waitfor"*)            Why="claude didn't /exit back to the shell";;
        *)                      Why="";;
    esac
    echo "canary FAILED: $Line"
    [ -n "$Why" ] && echo "    $Why"
done
grep -aq "wait[a-z]*: timed out" out/log.txt && Failed=1
echo "canary: Claude Code $Version, moss exit $Code, $([ $Failed = 0 ] && [ $Code = 0 ] && echo passed || echo FAILED) (log and captures in tests/canary/out)"
[ $Failed = 0 ] && [ $Code = 0 ]
