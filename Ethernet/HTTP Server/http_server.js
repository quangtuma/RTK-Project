/**
 * Tiny HTTP server to receive JSON from ESP32‑W5500
 *  - listens on 0.0.0.0:3000
 *  - expects POST /data  with JSON payload
 *  - prints the body and replies 200 OK
 *
 *  $ npm i express body-parser
 *  $ node server.js
 */
const express = require('express');
const bodyParser = require('body-parser');

const app = express();
app.use(bodyParser.json());                // parse Content‑Type: application/json

app.post('/data', (req, res) => {
  console.log('📥  Received from ESP32:', req.body);
  res.status(200).send('OK');             // simple ACK
});

const PORT = 8080;
app.listen(PORT, '0.0.0.0', () =>
  console.log(`🚀  Server ready at http://0.0.0.0:${PORT}`),
);