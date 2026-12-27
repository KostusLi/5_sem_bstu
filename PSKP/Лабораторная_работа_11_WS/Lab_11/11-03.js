const { WebSocketServer } = require('ws');

const wss = new WebSocketServer({ port: 4000 });
let msgCounter = 0;

setInterval(() => {
  msgCounter++;
  const msg = `11-03-server: ${msgCounter}`;
  wss.clients.forEach((client) => {
    if (client.readyState === 1) client.send(msg);
  });
}, 15000);

setInterval(() => {
  let alive = 0;
  wss.clients.forEach((client) => {
    if (client.isAlive === false) return client.terminate();
    client.isAlive = false;
    client.ping();
  });
  wss.clients.forEach((client) => {
    if (client.readyState === 1) alive++;
  });
  console.log('Alive connections:', alive);
}, 5000);

wss.on('connection', (ws) => {
  ws.isAlive = true;
  ws.on('pong', () => { ws.isAlive = true; });
});