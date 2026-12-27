const { Client } = require('rpc-websockets');
const ws = new Client('ws://localhost:4000');

ws.on('open', async () => {
  await ws.login({ username: 'u', password: 'p' });

  const results = await Promise.all([
    ws.call('square', [3]),
    ws.call('square', [5, 4]),
    ws.call('sum', [2]),
    ws.call('sum', [2, 4, 6, 8, 10]),
    ws.call('mul', [3]),
    ws.call('mul', [3, 5, 7, 9, 11, 13]),
    ws.call('fib', [1]),
    ws.call('fib', [2]),
    ws.call('fib', [7]),
    ws.call('fact', [0]),
    ws.call('fact', [5]),
    ws.call('fact', [10])
  ]);

  const labels = [
    'square(3)', 'square(5,4)', 'sum(2)', 'sum(2,4,6,8,10)',
    'mul(3)', 'mul(3,5,7,9,11,13)', 'fib(1)', 'fib(2)', 'fib(7)',
    'fact(0)', 'fact(5)', 'fact(10)'
  ];
  labels.forEach((l, i) => console.log(`${l} =`, results[i]));

  ws.close();
});