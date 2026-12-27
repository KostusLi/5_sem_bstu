const WebSocket = require('ws');
const fs = require('fs');

const ws = new WebSocket('ws://localhost:4000');
const outPath = `downloaded_${Date.now()}.bin`;
const stream = fs.createWriteStream(outPath);

ws.on('message', (data) => stream.write(data));
ws.on('close', () => { stream.end(); console.log('Saved:', outPath); });