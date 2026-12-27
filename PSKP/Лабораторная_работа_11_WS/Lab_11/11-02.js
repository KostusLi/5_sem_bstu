const { WebSocketServer } = require('ws');
const fs = require('fs');
const path = require('path');

const downloadDir = path.join(__dirname, 'download');
if (!fs.existsSync(downloadDir)) fs.mkdirSync(downloadDir);

const wss = new WebSocketServer({ port: 4000 });

wss.on('connection', (ws) => {
  const files = fs.readdirSync(downloadDir);
  const filePath = path.join(downloadDir, files[0]);
  const stream = fs.createReadStream(filePath);
  stream.on('data', (chunk) => ws.send(chunk));
  stream.on('end', () => ws.close());
});

