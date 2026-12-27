const { Server } = require('rpc-websockets');

const rpc = new Server({ port: 4000, host: 'localhost' });

rpc.register('square', (params) => {
  if (params.length === 1) return Math.PI * params[0] ** 2;
  if (params.length === 2) return params[0] * params[1];
  throw new Error('square expects 1 or 2 params');
});

rpc.register('sum', (params) => params.reduce((a, b) => a + b, 0));
rpc.register('mul', (params) => params.reduce((a, b) => a * b, 1));

rpc.register('fib', (params) => {
  const n = params[0];
  const arr = [0, 1];
  for (let i = 2; i < n; i++) arr.push(arr[i - 1] + arr[i - 2]);
  return arr.slice(0, n);
}).protected();

rpc.register('fact', (params) => {
  const n = params[0];
  let r = 1;
  for (let i = 2; i <= n; i++) r *= i;
  return r;
}).protected();

rpc.setAuth(() => true);