const WebSocket = require('ws');

const wss = new WebSocket.Server({ port: 5000 }, () => {
  console.log('Broadcast WS: ws://localhost:5000');
});

const clients = new Set();

wss.on('connection', (ws) => {
  clients.add(ws);
  console.log(`Клиент подключился. Всего: ${clients.size}`);

  ws.on('message', (data) => {
    const text = data.toString();
    console.log('Получено:', text);
    for (const c of clients) {
      if (c.readyState === WebSocket.OPEN) c.send(text);
    }
  });

  ws.on('close', () => {
    clients.delete(ws);
    console.log(`Клиент отключился. Всего: ${clients.size}`);
  });
});