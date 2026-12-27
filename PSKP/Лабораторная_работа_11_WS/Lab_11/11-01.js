const { WebSocketServer } = require('ws');
const fs = require('fs');
const path = require('path');

const uploadDir = path.join(__dirname, 'upload');
if (!fs.existsSync(uploadDir)) fs.mkdirSync(uploadDir);

const wss = new WebSocketServer({ port: 4000 });

wss.on('connection', (ws) => {
  const filePath = path.join(uploadDir, `file_${Date.now()}.bin`);
  const stream = fs.createWriteStream(filePath);

  ws.on('message', (data) => {
    stream.write(data);
  });

  ws.on('close', () => {
    stream.end();
    console.log('File saved:', filePath);
  });
});

console.log('11-01 server on ws://localhost:4000');