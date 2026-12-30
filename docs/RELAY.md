# The relay

The relay joins two or more players of Mare Nox (and the host and guests of Salt & Glow) in one room. It passes messages between them. It does not run the game and does not know the rules.

The relay is plain Node.js 20 or newer with no npm packages. The code is in `relay/`. Tests: `cd relay && npm test` (or `node --test test/*.test.js`). They start the relay on a free port of 127.0.0.1 and stop it themselves. The engine's two-process test over this relay (`net/test/relay_two.mjs`, run by `net/test/run.py`) uses `relay/server.js` the same way.

## What it keeps

Nothing. Rooms, orders and the journal live in memory only and are gone when a room ends or the relay stops. It writes no files and no database. Its log goes to standard output (the service journal) and holds no addresses, no names and no room codes. `GET /health` answers with counts only: rooms, lines, queued bytes, orders bytes and uptime.

## Limits

Every limit is in `relay/limits.js`: rooms, people, connections per address, message sizes, speeds, idle times and memory. Change them there and run the tests. The numbers marked "ours" there are not in the plan.

The main ones, so that the service file can be set to match:

- A connection that has not upgraded to WebSocket yet: at most 40 (`PENDING_MAX`), and it is cut after 5 s of silence.
- Addresses: an IPv6 address counts as its /64 network, so one customer cannot take a new allowance with each address. Wrong codes: 10 a minute per address, and 300 a minute from all of them together. The table of addresses holds 10 000 at most.
- A room with two people that does not start its war within 30 minutes ends. A Salt and Glow room ends after three hours, as a war does.
- Memory: a queued frame counts its bytes and 128 more, since a small piece takes about 100 bytes of memory beyond its bytes. Orders are packed into blocks of 4 KB, and a block counts in full. The queues of all lines together are 20 MB at most, and the orders of all rooms together 20 MB at most. Node itself takes about 57 MB, so the total is about 100 MB and the service file allows 150 MB.
- One room keeps at most 1.5 MB of orders; three hours of two busy people take about 1.1 MB. When all rooms together are full, the room that keeps most ends, not the one that happens to speak next.

## Run it on Linux behind Apache

The relay listens on 127.0.0.1 only. Apache takes the players' connections from the internet and passes them on. Apache needs `mod_proxy`, `mod_proxy_http`, `mod_proxy_wstunnel` and `mod_headers`.

### Service user and folder

```sh
sudo useradd --system --no-create-home --shell /usr/sbin/nologin mn2relay
sudo mkdir -p /opt/mare-nox
sudo git clone https://github.com/kblood/MareNox.git /opt/mare-nox/src
sudo chown -R root:root /opt/mare-nox
sudo chmod -R a+rX /opt/mare-nox
```

The service user only needs to read the code. It has no right to write anywhere.

### systemd unit

Save as `/etc/systemd/system/mn2-relay.service`:

```ini
[Unit]
Description=Mare Nox relay
After=network.target

[Service]
User=mn2relay
Group=mn2relay
WorkingDirectory=/opt/mare-nox/src/relay
ExecStart=/usr/bin/node index.js
Environment=RELAY_HOST=127.0.0.1
Environment=RELAY_PORT=8765
Environment=RELAY_TRUST_PROXY=1
Environment=RELAY_ORIGINS=https://games.example.org
KillSignal=SIGTERM
TimeoutStopSec=10
Restart=on-failure
MemoryMax=150M
NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes
PrivateTmp=yes
PrivateDevices=yes
ProtectKernelTunables=yes
ProtectControlGroups=yes
RestrictAddressFamilies=AF_INET AF_INET6 AF_UNIX
ReadOnlyPaths=/opt/mare-nox

[Install]
WantedBy=multi-user.target
```

`RELAY_TRUST_PROXY=1` makes the relay read the player's address from the last `X-Forwarded-For` entry, and only when the connection comes from 127.0.0.1. Leave it out if Apache is not in front.

`RELAY_ORIGINS` lists the web pages allowed to use the relay, comma-separated. Programs that send no `Origin` header are allowed. The default is no page.

Start it:

```sh
sudo systemctl daemon-reload
sudo systemctl enable --now mn2-relay
```

### Apache

Replace `relay.example.org` and the paths with your own. In the virtual host for port 443:

```apache
ProxyPreserveHost On
ProxyPass        /mn2/relay/health http://127.0.0.1:8765/health
ProxyPassReverse /mn2/relay/health http://127.0.0.1:8765/health
ProxyPass        /mn2/relay/ ws://127.0.0.1:8765/ retry=0 timeout=60
ProxyPassReverse /mn2/relay/ ws://127.0.0.1:8765/
RequestHeader    unset X-Forwarded-For
ProxyAddHeaders  On
```

The `RequestHeader unset` line drops any address a visitor sends. Apache then adds the real one, which the relay reads as the last entry.

Check it: `curl -s https://relay.example.org/mn2/relay/health` should print JSON with `"ok":true`.

## Update

```sh
cd /opt/mare-nox/src && sudo git pull
sudo systemctl restart mn2-relay
```

Restarting ends the rooms that are running. The relay tells the people in them why.

## Stop

```sh
sudo systemctl stop mn2-relay
```

The relay sends SIGTERM. It ends each room with a reason, closes every line and exits with code 0. A room that is still running is lost; nothing is kept.

## Check it is alive

`systemctl status mn2-relay` and `journalctl -u mn2-relay -n 50`. The log shows starts, stops, refusals by number and room events, never an address or a code.
