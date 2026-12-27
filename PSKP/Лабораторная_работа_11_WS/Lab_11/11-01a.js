const WebSocket = require('ws');
const fs = require('fs');

const ws = new WebSocket('ws://localhost:4000');
const filePath = process.argv[2];

ws.on('open', () => {
  const stream = fs.createReadStream(filePath);
  stream.on('data', (chunk) => ws.send(chunk));
  stream.on('end', () => ws.close());
});