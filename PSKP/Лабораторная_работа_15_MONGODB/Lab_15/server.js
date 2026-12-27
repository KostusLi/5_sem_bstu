const http = require('http');
const { MongoClient } = require('mongodb');
require('dotenv').config({ path: './atlas-credentials.env' });

const PORT = 3000;
const uri = process.env.MONGODB_URI;

if (!uri) {
    console.error('Алло, ты хоть env проверил???');
    process.exit(1);
}

const client = new MongoClient(uri);
let db;

async function connectDB() {
    try {
        await client.connect();
        db = client.db('BSTU');
        console.log('Работаем, братья');
    } catch (error) {
        console.error('Не работаем, братья:', error);
    }
}

function sendResponse(res, statusCode, data) {
    res.writeHead(statusCode, { 'Content-Type': 'application/json; charset=utf-8' });
    res.end(JSON.stringify(data));
}

function getRequestBody(req) {
    return new Promise((resolve, reject) => {
        let body = '';
        req.on('data', chunk => (body += chunk.toString()));
        req.on('error', () => reject(new Error('Ошибка чтения запроса')));
        req.on('end', () => {
            try {
                resolve(JSON.parse(body));
            } catch (e) {
                reject(new Error('Неверный формат JSON'));
            }
        });
    });
}

const resources = {
    faculties: {
        collection: 'faculty',
        key: 'faculty',
        notFound: 'Факультет не найден',
        exists: 'Факультет уже существует',
        children: { collection: 'pulpit', field: 'faculty', error: 'Нельзя удалить факультет: у него есть кафедры' }
    },
    pulpits: {
        collection: 'pulpit',
        key: 'pulpit',
        notFound: 'Кафедра не найдена',
        exists: 'Кафедра уже существует',
        parent: { collection: 'faculty', field: 'faculty', error: 'Факультет не существует' }
    }
};

async function handleResource(req, res, config, resourceId) {
    const collection = db.collection(config.collection);
    const key = config.key;

    if (req.method === 'GET' && !resourceId) {
        try {
            const data = await collection.find({}).toArray();
            return sendResponse(res, 200, data);
        } catch (err) {
            return sendResponse(res, 500, { error: err.message });
        }
    }

    if (req.method === 'POST' && !resourceId) {
        let body;
        try {
            body = await getRequestBody(req);
        } catch (err) {
            return sendResponse(res, 400, { error: err.message });
        }
        try {
            if (!body[key]) {
                return sendResponse(res, 400, { error: `Не указано поле ${key}` });
            }
            
            if (config.parent) {
                const value = body[config.parent.field];
                if (!value) {
                    return sendResponse(res, 400, { error: `Не указано поле ${config.parent.field}` });
                }
                const parentDoc = await db.collection(config.parent.collection).findOne({ [config.parent.field]: value });
                if (!parentDoc) {
                    return sendResponse(res, 400, { error: config.parent.error });
                }
            }

            const existing = await collection.findOne({ [key]: body[key] });

            if (existing) {
                return sendResponse(res, 400, { error: config.exists });
            }

            const result = await collection.insertOne(body);
            const inserted = await collection.findOne({ _id: result.insertedId });
            return sendResponse(res, 201, inserted);
        } catch (err) {
            return sendResponse(res, 500, { error: err.message });
        }
    }

    if (req.method === 'PUT' && !resourceId) {
        let body;
        try {
            body = await getRequestBody(req);
        } catch (err) {
            return sendResponse(res, 400, { error: err.message });
        }
        try {
            if (!body[key]) {
                return sendResponse(res, 400, { error: `Не указано поле ${key}` });
            }

            if (config.parent && body[config.parent.field] !== undefined) {
                const parentDoc = await db
                    .collection(config.parent.collection)
                    .findOne({ [config.parent.field]: body[config.parent.field] });
                if (!parentDoc) {
                    return sendResponse(res, 400, { error: config.parent.error });
                }
            }

            const { _id, ...fields } = body;
            const result = await collection.updateOne({ [key]: body[key] }, { $set: fields });
            if (result.matchedCount === 0) {
                return sendResponse(res, 404, { error: config.notFound });
            }
            const updated = await collection.findOne({ [key]: body[key] });
            return sendResponse(res, 200, updated);
        } catch (err) {
            return sendResponse(res, 500, { error: err.message });
        }
    }

    if (req.method === 'DELETE' && resourceId) {
        try {
            const deleted = await collection.findOne({ [key]: resourceId });
            if (!deleted) {
                return sendResponse(res, 404, { error: config.notFound });
            }

            if (config.children) {
                const count = await db
                    .collection(config.children.collection)
                    .countDocuments({ [config.children.field]: resourceId });
                if (count > 0) {
                    return sendResponse(res, 409, { error: config.children.error });
                }
            }

            await collection.deleteOne({ [key]: resourceId });
            return sendResponse(res, 200, deleted);
        } catch (err) {
            return sendResponse(res, 500, { error: err.message });
        }
    }

    return sendResponse(res, 404, { error: 'Маршрут не найден' });
}

const server = http.createServer(async (req, res) => {

    if (req.method === 'OPTIONS') {
        res.writeHead(204);
        res.end();
        return;
    }

    const pathname = req.url.split('?')[0];
    const urlParts = pathname.split('/').filter(part => part !== '');

    if (urlParts[0] !== 'api') {
        return sendResponse(res, 404, { error: 'Маршрут не найден' });
    }

    const resource = urlParts[1];
    let resourceId;
    try {
        resourceId = urlParts[2] ? decodeURIComponent(urlParts[2]) : undefined;
    } catch (e) {
        return sendResponse(res, 400, { error: 'Неверный формат URL' });
    }

    if (!db) {
        return sendResponse(res, 500, { error: 'База данных не подключена' });
    }

    const config = resources[resource];
    if (!config) {
        return sendResponse(res, 404, { error: 'Маршрут не найден' });
    }

    return handleResource(req, res, config, resourceId);
});

connectDB().then(() => {
    server.listen(PORT, () => {
        console.log(`Сервер запущен на порту ${PORT}`);
    });
});