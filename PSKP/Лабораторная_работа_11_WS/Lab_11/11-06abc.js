const WebSocket = require('ws');
const event = process.argv[2];
const ws = new WebSocket('ws://localhost:4000');

ws.on('open', () => {
  ws.send(JSON.stringify({ sub: event }));
  console.log(`Subscribed to ${event}`);
});

ws.on('message', (data) => {
  const msg = JSON.parse(data.toString());
  if (msg.event === event) console.log(`Event ${event} received!`);
});