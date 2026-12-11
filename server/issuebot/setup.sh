#!/bin/sh
# Installs or updates the issue bot on the server machine, next to the game server.
# Run from the folder that holds bot.js:   sudo sh setup.sh
# The two secrets live in /etc/halo3-issuebot.env (readable by root only), never in the repo:
#   DISCORD_TOKEN=...
#   ANTHROPIC_API_KEY=...
# Optional there too (defaults shown): MONTHLY_BUDGET_USD=5 DAILY_LIMIT=100 USER_DAILY_LIMIT=8 USER_HOURLY_LIMIT=3
#   USER_COOLDOWN_S=60 MIN_ACCOUNT_AGE_DAYS=7 CHANNELS=<id>,<id> (only answer in these channels; default the
#   Discord's support channel, CHANNELS= with nothing after it for any channel)
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
[ "$(id -u)" = 0 ] || { echo "run with sudo"; exit 1; }
[ -f "$HERE/bot.js" ] || { echo "bot.js not found in $HERE"; exit 1; }
id halo3bot >/dev/null 2>&1 || useradd --system --home /opt/halo3-issuebot --shell /usr/sbin/nologin halo3bot
mkdir -p /opt/halo3-issuebot/data
cp "$HERE/bot.js" "$HERE/package.json" "$HERE/package-lock.json" "$HERE/knowledge.md" /opt/halo3-issuebot/
cd /opt/halo3-issuebot
# the dependencies are plain JavaScript: a node_modules.tar.gz made elsewhere (tar czf node_modules.tar.gz
# node_modules after npm ci) saves installing npm on the server
if [ -f "$HERE/node_modules.tar.gz" ]; then
    rm -rf node_modules
    tar xzf "$HERE/node_modules.tar.gz"
else
    command -v npm >/dev/null || { apt-get update -q; DEBIAN_FRONTEND=noninteractive apt-get install -y -q npm; }
    npm ci --omit=dev --no-audit --no-fund
fi
chown -R halo3bot:halo3bot /opt/halo3-issuebot

if [ ! -f /etc/halo3-issuebot.env ]; then
    printf 'DISCORD_TOKEN=\nANTHROPIC_API_KEY=\n' > /etc/halo3-issuebot.env
fi
chmod 600 /etc/halo3-issuebot.env

cat > /etc/systemd/system/halo3-issuebot.service <<EOF
[Unit]
Description=Halo 3 Reloaded Discord issue bot
After=network-online.target
Wants=network-online.target

[Service]
User=halo3bot
WorkingDirectory=/opt/halo3-issuebot
EnvironmentFile=/etc/halo3-issuebot.env
Environment=DATA_DIR=/opt/halo3-issuebot/data
ExecStart=/usr/bin/node /opt/halo3-issuebot/bot.js
Restart=always
# Discord allows 1000 logins a day: never restart in a tight loop (bot.js also waits before exiting)
RestartSec=60
NoNewPrivileges=true
ProtectSystem=strict
ReadWritePaths=/opt/halo3-issuebot/data
# the game server comes first on this 1 GB machine
MemoryMax=200M
Nice=10

[Install]
WantedBy=multi-user.target
EOF

systemctl daemon-reload
systemctl enable halo3-issuebot
if grep -q '^DISCORD_TOKEN=.\+' /etc/halo3-issuebot.env && grep -q '^ANTHROPIC_API_KEY=.\+' /etc/halo3-issuebot.env; then
    systemctl restart halo3-issuebot
    echo "issue bot (re)started:  journalctl -u halo3-issuebot -f"
else
    echo "fill in /etc/halo3-issuebot.env, then: sudo systemctl restart halo3-issuebot"
fi
