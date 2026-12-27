const WebSocket = require('ws');
const readline = require('readline');

const ws = new WebSocket('ws://localhost:5000');
const rl = readline.createInterface({ input: process.stdin });

ws.on('open', () => {
  console.log('Подключено к broadcast-серверу. Вводите сообщения:');
  rl.on('line', (line) => ws.send(line));
});

ws.on('message', (data) => {
  console.log('ОТ других: ', data.toString());
});

ws.on('close', () => {
  console.log('Соединение закрыто');
  rl.close();
});

ws.on('error', (e) => console.error('Ошибка:', e.message));