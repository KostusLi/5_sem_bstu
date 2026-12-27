const WebSocket = require('ws');
const clientName = process.argv[2] || 'anon';
const ws = new WebSocket('ws://localhost:4000');

ws.on('open', () => {
  const msg = { client: clientName, timestamp: Date.now() };
  ws.send(JSON.stringify(msg));
});

ws.on('message', (data) => {
  console.log('Response:', JSON.parse(data.toString()));
  ws.close();
});