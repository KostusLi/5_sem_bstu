const http = require('http');
const fs = require('fs');
const path = require('path');
const { sql, getPool } = require('./db');

const PORT = 3000;

function sendJSON(res, statusCode, data) {
    res.writeHead(statusCode, { 'Content-Type': 'application/json; charset=utf-8' });
    res.end(JSON.stringify(data));
}

function getRequestBody(req) {
    return new Promise((resolve, reject) => {
        let body = '';
        req.on('data', chunk => { body += chunk.toString(); });
        req.on('end', () => {
            try {
                resolve(body ? JSON.parse(body) : {});
            } catch (e) {
                reject(new Error('Invalid JSON'));
            }
        });
        req.on('error', reject);
    });
}

const tablesMap = {
    'api/faculties': { table: 'FACULTY', pk: 'FACULTY', fields: ['FACULTY_NAME'] },
    'api/pulpits': { table: 'PULPIT', pk: 'PULPIT', fields: ['PULPIT_NAME', 'FACULTY'] },
    'api/subjects': { table: 'SUBJECT', pk: 'SUBJECT', fields: ['SUBJECT_NAME', 'PULPIT'] },
    'api/auditoriumtypes': { table: 'AUDITORIUM_TYPE', pk: 'AUDITORIUM_TYPE', fields: ['AUDITORIUM_TYPENAME'] },
    'api/auditoriums': { table: 'AUDITORIUM', pk: 'AUDITORIUM', fields: ['AUDITORIUM_NAME', 'AUDITORIUM_CAPACITY', 'AUDITORIUM_TYPE'] }
};

const server = http.createServer(async (req, res) => {
    const method = req.method;
    const urlPath = req.url.split('?')[0];
    
    if (method === 'GET' && urlPath === '/') {
        fs.readFile(path.join(__dirname, 'public', 'index.html'), 'utf8', (err, data) => {
            if (err) {
                res.writeHead(500, { 'Content-Type': 'text/plain' });
                res.end('Ошибка чтения HTML файла');
            } else {
                res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' });
                res.end(data);
            }
        });
        return;
    }

    if (urlPath.startsWith('/api/')) {
        const parts = urlPath.split('/');
        const routeKey = `api/${parts[2]}`; 
        const idParam = parts[3];

        const tableInfo = tablesMap[routeKey];

        if (!tableInfo) {
            return sendJSON(res, 404, { error: 'API route not found' });
        }

        try {
            const pool = await getPool();

            if (method === 'GET') {
                const result = await pool.request().query(`SELECT * FROM ${tableInfo.table}`);
                return sendJSON(res, 200, result.recordset);
            }

            if (method === 'POST') {
                const body = await getRequestBody(req);
                const request = pool.request();
                
                const uniquePrefix = 'p' + Date.now() + '_';

                const columns = [];
                const values = [];
                tableInfo.fields.forEach((field, i) => {
                    const paramName = `${uniquePrefix}${i}`;
                    columns.push(field);
                    values.push(`@${paramName}`);
                    request.input(paramName, body[field]);
                });

                const query = `INSERT INTO ${tableInfo.table} (${columns.join(', ')}) OUTPUT INSERTED.* VALUES (${values.join(', ')})`;
                const result = await request.query(query);
                return sendJSON(res, 201, result.recordset[0]);
            }

            if (method === 'PUT') {
                const body = await getRequestBody(req);
                const request = pool.request();
                
                const pkValue = body[tableInfo.pk]; 
                if (!pkValue) return sendJSON(res, 400, { error: 'Primary key is required in body' });

                const uniquePrefix = 'u' + Date.now() + '_';

                const setClauses = [];
                tableInfo.fields.forEach((field, i) => {
                    if (body[field] !== undefined) {
                        const paramName = `${uniquePrefix}${i}`;
                        setClauses.push(`${field} = @${paramName}`);
                        request.input(paramName, body[field]);
                    }
                });

                const pkParamName = `${uniquePrefix}pk`;
                request.input(pkParamName, pkValue);
                
                const query = `UPDATE ${tableInfo.table} SET ${setClauses.join(', ')} OUTPUT INSERTED.* WHERE ${tableInfo.pk} = @${pkParamName}`;
                const result = await request.query(query);
                
                if (result.recordset.length === 0) return sendJSON(res, 404, { error: 'Record not found' });
                return sendJSON(res, 200, result.recordset[0]);
            }

            if (method === 'DELETE') {
                if (!idParam) return sendJSON(res, 400, { error: 'ID parameter missing in URL' });
                
                const request = pool.request();
                const idNumber = parseInt(idParam);

                const query = `DELETE FROM ${tableInfo.table} OUTPUT DELETED.* WHERE ${tableInfo.pk} = ${idNumber}`;
                
                const result = await request.query(query);
                
                if (result.recordset.length === 0) return sendJSON(res, 404, { error: 'Record not found' });
                return sendJSON(res, 200, result.recordset[0]);
            }

        } catch (err) {
            console.error(err);
            return sendJSON(res, 500, { error: err.message });
        }
    }

    sendJSON(res, 404, { error: 'Not Found' });
});

server.listen(PORT, () => {
    console.log(`Server has started http://localhost:${PORT}`);
});