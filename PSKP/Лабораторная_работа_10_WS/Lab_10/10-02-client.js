const WebSocket = require('ws');

const ws = new WebSocket('ws://localhost:4000');

let n = 0;
let timer = null;

ws.on('open', () => {
  console.log('WS открыт');
  timer = setInterval(() => {
    n++;
    const msg = `10-01-client: ${n}`;
    ws.send(msg);
    console.log('->', msg);
  }, 3000);
});

ws.on('message', (data) => {
  console.log('<-', data.toString());
});

ws.on('close', () => console.log('WS закрыт'));
ws.on('error', (e) => console.error('Ошибка:', e.message));

setTimeout(() => {
  if (timer) clearInterval(timer);
  if (ws.readyState === WebSocket.OPEN) ws.close();
}, 25000);