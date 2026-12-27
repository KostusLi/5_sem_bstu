const { WebSocketServer } = require('ws');
const wss = new WebSocketServer({ port: 4000 });

wss.on('connection', (ws) => {
  ws.on('message', (raw) => {
    const msg = JSON.parse(raw.toString());
    if (msg.notify) console.log('Notification received:', msg.notify);
  });
});