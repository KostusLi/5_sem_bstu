const http = require('http');
const WebSocket = require('ws');

const HTML = `<!DOCTYPE html>
<html lang="ru">
<head>
  <meta charset="utf-8">
  <title>10-01</title>
</head>
<body>
  <h1>10-01</h1>
  <button id="startBtn">startWS</button>
  <pre id="log"></pre>
  <script>
    const btn = document.getElementById('startBtn');
    const log = document.getElementById('log');

    btn.addEventListener('click', () => {
      const ws = new WebSocket('ws://localhost:4000');
      let n = 0;
      let timer = null;

      ws.onopen = () => {
        log.textContent += 'WS открыт\\n';
        timer = setInterval(() => {
          n++;
          const msg = '10-01-client: ' + n;
          ws.send(msg);
          log.textContent += '-> ' + msg + '\\n';
        }, 3000);
      };

      ws.onmessage = (e) => {
        log.textContent += '<- ' + e.data + '\\n';
      };

      ws.onclose = () => {
        log.textContent += 'WS закрыт\\n';
      };

      setTimeout(() => {
        if (timer) clearInterval(timer);
        if (ws.readyState === WebSocket.OPEN) ws.close();
      }, 25000);
    });
  </script>
</body>
</html>`;

const httpServer = http.createServer((req, res) => {
  if (req.method === 'GET' && req.url === '/start') {
    res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' });
    res.end(HTML);
  } else {
    res.writeHead(400, { 'Content-Type': 'text/plain; charset=utf-8' });
    res.end('Bad Request');
  }
});

httpServer.listen(3000, () => {
  console.log('HTTP: http://localhost:3000/start');
});

const wss = new WebSocket.Server({ port: 4000 }, () => {
  console.log('WS: ws://localhost:4000');
});

wss.on('connection', (ws) => {
  console.log('Клиент подключился');
  let lastN = 0;
  let k = 0;

  ws.on('message', (data) => {
    const text = data.toString();
    console.log('Получено:', text);
    const m = text.match(/10-01-client:\s*(\d+)/);
    if (m) lastN = Number(m[1]);
  });

  const timer = setInterval(() => {
    k++;
    const msg = `10-01-server: ${lastN}->${k}`;
    if (ws.readyState === WebSocket.OPEN) {
      ws.send(msg);
      console.log('Отправлено:', msg);
    }
  }, 5000);

  ws.on('close', () => {
    clearInterval(timer);
    console.log('Клиент отключился');
  });
});