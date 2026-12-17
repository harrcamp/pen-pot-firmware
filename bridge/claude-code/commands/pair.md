---
description: Pair this computer with your Pen Pot. Hold both buttons on the cup for 5 seconds, then run /pen-pot:pair with the code it shows.
argument-hint: CODE (12 letters and numbers from the cup's screen)
allowed-tools: Bash(sh "${CLAUDE_PLUGIN_ROOT}/bin/pen-pot-hook" pair:*)
---

Run this command with the Bash tool exactly as written, then tell the user its output in one sentence. Do not change the code they gave.

```
sh "${CLAUDE_PLUGIN_ROOT}/bin/pen-pot-hook" pair --data "${CLAUDE_PLUGIN_DATA}" "$ARGUMENTS"
```

If the code contains anything other than letters, numbers, spaces and dashes, do not run the command; ask them to check the code instead. If they ran it without a code, tell them: on the cup, hold both buttons for 5 seconds until a 12-character code appears, then run `/pen-pot:pair` followed by that code.
