// Run: node server.js   (Node 18+, nothing to install)
const http = require('http');
const fs = require('fs');
const path = require('path');

const PORT = 3000;
const KEY = 'eee-project-key';            // must match the ESP32 sketch
const FILE = path.join(__dirname, 'logs.jsonl');
const EVENTS = ['vote', 'fire_on', 'fire_off', 'exit_open', 'exit_closed'];

const logs = fs.existsSync(FILE)
  ? fs.readFileSync(FILE, 'utf8').split('\n').flatMap(line => {
      try { return [JSON.parse(line)]; } catch { return []; }
    })
  : [];

const stamp = ms => new Date(ms).toLocaleString('en-GB', { timeZone: 'Asia/Dhaka', hour12: true });

function send(res, code, body, type = 'application/json') {
  res.writeHead(code, { 'Content-Type': type });
  res.end(type === 'application/json' ? JSON.stringify(body) : body);
}

http.createServer((req, res) => {
  const url = req.url.split('?')[0];

  if (req.method === 'POST' && url === '/api/log') {
    if (req.headers['x-api-key'] !== KEY) return send(res, 401, { error: 'bad key' });
    let raw = '';
    req.on('data', chunk => { raw += chunk; if (raw.length > 1000) req.destroy(); });
    req.on('end', () => {
      let d;
      try { d = JSON.parse(raw); } catch { return send(res, 400, { error: 'bad JSON' }); }
      const badVote = d?.event === 'vote' && !(Number.isInteger(d.option) && d.option >= 1 && d.option <= 6);
      if (!d || !EVENTS.includes(d.event) || badVote) return send(res, 400, { error: 'bad data' });

      // age_ms = how long the ESP32 held the event before it got through
      const at = Date.now() - (Number(d.age_ms) || 0);
      const entry = { id: logs.length + 1, event: d.event, option: d.event === 'vote' ? d.option : null, at, time: stamp(at) };
      logs.push(entry);
      fs.appendFileSync(FILE, JSON.stringify(entry) + '\n');
      send(res, 201, entry);
    });
    return;
  }

  if (url === '/api/logs') return send(res, 200, logs);
  if (url === '/api/logs.csv') {
    const rows = logs.map(l => `${l.id},${l.event},${l.option ?? ''},"${l.time}"`);
    res.setHeader('Content-Disposition', 'attachment; filename="logs.csv"');
    return send(res, 200, ['id,event,option,time', ...rows].join('\n'), 'text/csv');
  }
  if (url === '/') return send(res, 200, fs.readFileSync(path.join(__dirname, 'index.html')), 'text/html; charset=utf-8');
  send(res, 404, { error: 'not found' });
}).listen(PORT, () => console.log(`Dashboard: http://localhost:${PORT}`));
