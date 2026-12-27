const { Client } = require('rpc-websockets');
const ws = new Client('ws://localhost:4000');

ws.on('open', async () => {
  await ws.login({ username: 'u', password: 'p' });

  console.log('square(3) =', await ws.call('square', [3]));
  console.log('square(5,4) =', await ws.call('square', [5, 4]));
  console.log('sum(2) =', await ws.call('sum', [2]));
  console.log('sum(2,4,6,8,10) =', await ws.call('sum', [2, 4, 6, 8, 10]));
  console.log('mul(3) =', await ws.call('mul', [3]));
  console.log('mul(3,5,7,9,11,13) =', await ws.call('mul', [3, 5, 7, 9, 11, 13]));
  console.log('fib(1) =', await ws.call('fib', [1]));
  console.log('fib(2) =', await ws.call('fib', [2]));
  console.log('fib(7) =', await ws.call('fib', [7]));
  console.log('fact(0) =', await ws.call('fact', [0]));
  console.log('fact(5) =', await ws.call('fact', [5]));
  console.log('fact(10) =', await ws.call('fact', [10]));
  ws.close();
});