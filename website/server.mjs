import { createServer } from 'node:http';
import { readFile } from 'node:fs/promises';
import { extname } from 'node:path';

const dist = new URL('./dist/', import.meta.url);
const contentTypes = {
    '.html': 'text/html; charset=utf-8',
    '.css': 'text/css; charset=utf-8',
    '.js': 'text/javascript; charset=utf-8',
    '.json': 'application/json; charset=utf-8',
    '.webp': 'image/webp',
    '.png': 'image/png',
    '.woff2': 'font/woff2',
    '.svg': 'image/svg+xml',
    '.zip': 'application/zip',
    '.txt': 'text/plain; charset=utf-8',
};

const publicFiles = new Map([
    ['/', 'index.html'],
    ['/index.html', 'index.html'],
    ['/style.css', 'style.css'],
    ['/site.js', 'site.js'],
    ['/launcher.json', 'launcher.json'],
    ['/blue-goose.example.json', 'blue-goose.example.json'],
    ['/blue-goose-sample.zip', 'blue-goose-sample.zip'],
    ['/api/launcher', 'launcher.json'],
]);

const server = createServer(async (request, response) => {
    const head = request.method === 'HEAD';
    const send = (status, contentType, body, cache = 'no-cache', headers = {}) => {
        response.writeHead(status, {
            'Content-Type': contentType,
            'Content-Length': Buffer.byteLength(body),
            'Cache-Control': cache,
            'X-Content-Type-Options': 'nosniff',
            'Referrer-Policy': 'no-referrer',
            'Content-Security-Policy':
                "default-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'; object-src 'none'",
            ...headers,
        });
        response.end(head ? undefined : body);
    };

    if (!head && request.method !== 'GET') {
        send(405, 'text/plain; charset=utf-8', 'Method not allowed', 'no-store', { Allow: 'GET, HEAD' });
        return;
    }

    const path = (request.url || '/').split('?')[0];
    const asset = /^\/assets\/[a-z0-9-]+\.(webp|png|woff2|svg|txt)$/.test(path);
    const file = publicFiles.get(path) || (asset ? path.slice(1) : null);
    if (!file) {
        send(404, 'text/plain; charset=utf-8', 'Not found');
        return;
    }

    try {
        const body = await readFile(new URL(file, dist));
        const cache = asset ? 'public, max-age=86400' : 'no-cache';
        send(200, contentTypes[extname(file)], body, cache);
    } catch (error) {
        if (error.code === 'ENOENT' && asset) {
            send(404, 'text/plain; charset=utf-8', 'Not found');
            return;
        }
        console.error(error.message);
        send(500, 'text/plain; charset=utf-8', 'Site files unavailable', 'no-store');
    }
});

const host = process.env.HOST || '127.0.0.1';
const port = Number(process.env.PORT || 4177);
server.listen(port, host, () => {
    console.log(`Blue Goose Launcher is listening on http://${host}:${server.address().port}`);
});
