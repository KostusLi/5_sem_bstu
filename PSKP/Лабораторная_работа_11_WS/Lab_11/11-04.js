const { WebSocketServer } = require('ws');

const wss = new WebSocketServer({ port: 4000 });
let counter = 0;

wss.on('connection', (ws) => {
  ws.on('message', (raw) => {
    const req = JSON.parse(raw.toString());
    counter++;
    const resp = {
      server: counter,
      client: req.client,
      timestamp: req.timestamp
    };
    ws.send(JSON.stringify(resp));
  });
});