const { spawn } = require('child_process');

const clients = [
    'client1.js', 'client2.js', 'client3.js', 'client4.js',
    'client5.js', 'client6.js', 'client7.js', 'client8.js'
];

const server = spawn('node', ['server.js'], { stdio: 'inherit' });

setTimeout(async () => {
    for (const client of clients) {
        await new Promise(resolve => {
            const child = spawn('node', [client], { stdio: 'inherit' });
            child.on('close', resolve);
        });
    }
}, 1000);