// A synthetic TCP connection only to a verifier-owned loopback listener.
import net from 'node:net';
const port = Number(process.argv[2]);
if (!Number.isInteger(port) || port < 1024 || port > 65535) throw new Error('Invalid probe port');
const socket = net.createConnection({ host: '127.0.0.1', port });
socket.setTimeout(3000);
socket.once('connect', () => { console.log(JSON.stringify({ connected: true })); socket.end(); });
socket.once('error', error => {
  console.log(JSON.stringify({ connected: false, code: error.code }));
  process.exitCode = 1;
});
socket.once('timeout', () => {
  console.log(JSON.stringify({ connected: false, code: 'TIMEOUT' }));
  process.exitCode = 2;
  socket.destroy();
});
