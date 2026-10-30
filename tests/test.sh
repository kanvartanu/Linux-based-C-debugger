#!/bin/bash
# The verifier entrypoint: builds the agent's debugger, runs the baked pytest
# suite and writes the reward. Both reward files carry the same literal (Harbor
# reads reward.json first when both exist); 0 is written first so a verifier
# that crashes still scores 0, and the verdict is written again at the end so a
# subject process that tampered with the files while pytest was running cannot
# leave a 1 behind. Never install anything here: the verifier runs offline, so
# verifier dependencies belong in tests/Dockerfile. The reward files stay
# world-readable for the host user that collects them; only write access is
# taken away, so the unprivileged subject the suite launches cannot reach in
# and rewrite the verdict while pytest is running.

chmod 755 /logs/verifier 2>/dev/null || true

echo 0 > /logs/verifier/reward.txt
echo '{"reward": 0}' > /logs/verifier/reward.json
chmod 644 /logs/verifier/reward.txt /logs/verifier/reward.json 2>/dev/null || true

# Build the agent's debugger with the exact command instruction.md pins. A
# failure here is deliberately not fatal: the suite's first test reports
# "debugger not built" and the reward stays 0, with a readable CTRF report.
if [ -d /app ]; then
    ( cd /app && timeout 300 gcc -Wall -o /tests/trnsDebgr *.c ) 2>&1 | tail -40
fi

if pytest --ctrf /logs/verifier/ctrf.json /tests/test_outputs.py -rA; then
    echo 1 > /logs/verifier/reward.txt
    echo '{"reward": 1}' > /logs/verifier/reward.json
else
    echo 0 > /logs/verifier/reward.txt
    echo '{"reward": 0}' > /logs/verifier/reward.json
fi

exit 0
