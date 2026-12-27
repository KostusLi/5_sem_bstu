const { WebSocketServer } = require('ws');
const readline = require('readline');

const wss = new WebSocketServer({ port: 4000 });
const subs = { A: new Set(), B: new Set(), C: new Set() };

wss.on('connection', (ws) => {
  ws.on('message', (raw) => {
    const msg = JSON.parse(raw.toString());
    if (msg.sub) subs[msg.sub].add(ws);
  });
  ws.on('close', () => {
    Object.values(subs).forEach((set) => set.delete(ws));
  });
});

const rl = readline.createInterface({ input: process.stdin });
rl.on('line', (line) => {
  const ev = line.trim().toUpperCase();
  if (['A', 'B', 'C'].includes(ev)) {
    subs[ev].forEach((ws) => {
      if (ws.readyState === 1) ws.send(JSON.stringify({ event: ev }));
    });
    console.log('Emitted', ev);
  }
});