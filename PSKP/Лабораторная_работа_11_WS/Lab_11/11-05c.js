const { Client } = require('rpc-websockets');
const ws = new Client('ws://localhost:4000');

ws.on('open', async () => {
  await ws.login({ username: 'u', password: 'p' });

  const [sq3, sq54, mulLong, fib7, mul246] = await Promise.all([
    ws.call('square', [3]),
    ws.call('square', [5, 4]),
    ws.call('mul', [3, 5, 7, 9, 11, 13]),
    ws.call('fib', [7]),
    ws.call('mul', [2, 4, 6])
  ]);

  const fib7sum = fib7.reduce((a, b) => a + b, 0);
  const expr1 = sq3 + sq54 + mulLong + fib7sum;
  const expr2 = expr1 * mul246;

  console.log('sum(square(3), square(5,4), mul(...)) + fib(7) =', expr1);
  console.log('expr1 * mul(2,4,6) =', expr2);
  ws.close();
});