#!/bin/sh
# Every headless test set (build first). Each prints its result lines; out/ and reference/ stay local.
cd "$(dirname "$0")" || exit 1
for Set in smoke layout fold terminal browser preview goto view focus cloud background settings find tabs links shells other_shells; do sh run_set.sh $Set "$1"; done
sh agents/run.sh "$1"
sh sessions/run.sh "$1"
sh session/run.sh "$1"
sh windows/run.sh "$1"
sh accounts/run.sh "$1"
sh claude_ui/run.sh "$1"
sh remote/run.sh "$1"
