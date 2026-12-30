/*
 * client.js
 * Talks to the BNM Explorer HTTP API with no dependencies.
 */

const http = require('http');

function client(host, port) {
    const target = { host: host.replace(/^\[|\]$/g, ''), port: Number(port) || 4192 };

    function request(method, path, body, timeout) {
        return new Promise((resolve, reject) => {
            const payload = body === undefined ? null : Buffer.from(JSON.stringify(body));
            const req = http.request({
                ...target, path, method, timeout: timeout || 8000,
                headers: payload ? { 'Content-Type': 'application/json', 'Content-Length': payload.length } : {}
            }, res => {
                const chunks = [];
                res.on('error', reject);
                res.on('aborted', () => reject(new Error('Bridge response interrupted')));
                res.on('data', chunk => chunks.push(chunk));
                res.on('end', () => {
                    let data = null;
                    try { data = JSON.parse(Buffer.concat(chunks).toString('utf8')); } catch (error) { data = null; }
                    if (res.statusCode >= 400 || (data && data.error)) reject(new Error((data && data.error) || 'HTTP ' + res.statusCode));
                    else if (!data || typeof data !== 'object') reject(new Error('Invalid bridge response for ' + path.split('?')[0]));
                    else resolve(data);
                });
            });
            req.on('timeout', () => req.destroy(new Error('timed out')));
            req.on('error', reject);
            if (payload) req.write(payload);
            req.end();
        });
    }

    return {
        host: target.host,
        port: target.port,
        get: (path, timeout) => request('GET', path, undefined, timeout),
        post: (path, body, timeout) => request('POST', path, body === undefined ? {} : body, timeout || 20000)
    };
}

module.exports = { client };
