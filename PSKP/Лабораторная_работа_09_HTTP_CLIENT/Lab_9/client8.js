const http = require('http');
const fs = require('fs');

const options = {
    hostname: 'localhost',
    port: 3000,
    path: '/download',
    method: 'GET'
};

const req = http.request(options, (res) => {
    console.log('№8');
    console.log(`Статус: ${res.statusCode}`);
    
    const fileStream = fs.createWriteStream('ACDC.txt');
    
    res.on('data', (chunk) => {
        fileStream.write(chunk);
    });
    
    res.on('end', () => {
        fileStream.end();
        console.log('Файл ACDC.txt успешно получен и сохранен!');
    });
});

req.on('error', (e) => console.error(`Ошибка: ${e.message}`));
req.end();