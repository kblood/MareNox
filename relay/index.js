'use strict';
// Starts the relay from the environment. It listens on the machine itself only; Apache passes the
// players' connections on to it (docs/RELAY.md).
//   RELAY_PORT           port on the loopback address (default 8765)
//   RELAY_HOST           must be a loopback address (default 127.0.0.1); anything else is refused
//   RELAY_ORIGINS        comma-separated pages allowed to use the relay (their Origin header); none by default
//   RELAY_TRUST_PROXY    1 when Apache is in front: the player's address is then its X-Forwarded-For
// SIGTERM and SIGINT stop it cleanly: the rooms end with a reason and the lines are closed.

const { createRelay } = require('./server');

const LOOPBACK = ['127.0.0.1', '::1', 'localhost'];

function main(env) {
  const host = env.RELAY_HOST || '127.0.0.1';
  if (!LOOPBACK.includes(host)) {
    process.stderr.write('RELAY_HOST must be a loopback address; the relay listens on this machine only.\n');
    process.exit(2);
  }
  const port = Number(env.RELAY_PORT || 8765);
  const origins = String(env.RELAY_ORIGINS || '').split(',').map((s) => s.trim()).filter(Boolean);
  const relay = createRelay({ origins, trustProxy: env.RELAY_TRUST_PROXY === '1' });
  relay.listen(port, host).catch((err) => {
    process.stderr.write('The relay could not listen: ' + err.code + '\n');
    process.exit(1);
  });
  let stopping = false;
  const stop = () => {
    if (stopping) return;
    stopping = true;
    relay.close().then(() => process.exit(0));
  };
  process.on('SIGTERM', stop);
  process.on('SIGINT', stop);
  return relay;
}

if (require.main === module) main(process.env);

module.exports = { main };
