const WebSocket = require('ws');
const readline = require('readline');
const ws = new WebSocket('ws://localhost:4000');

const rl = readline.createInterface({ input: process.stdin });
rl.on('line', (line) => {
  const n = line.trim().toUpperCase();
  if (['A', 'B', 'C'].includes(n)) {
    ws.send(JSON.stringify({ notify: n }));
  }
});