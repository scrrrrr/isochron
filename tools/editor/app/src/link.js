// isochron Editor – the USB link to isochron in USB Serial Mode
// (Web Serial; protocol in docs/EDITOR_LINK.md).
// One command at a time, each answered by one line ("OK …" or "ERR …"). Between commands a PING
// every 2 s keeps the session (the module ends one after 6 s of silence); the PING runs in a
// worker because Chrome slows the timers of a hidden tab to once a minute.
'use strict';
const Link = (() => {
  const L = {
    port: null,
    info: '',
    onLost: null,
    onBusy: null,
    current: 'CURRENT', // the command for the Current State: ACTIVE before protocol 2
    currentFormat: 'isochron-current',
  };
  let writer = null,
    reader = null,
    buffer = '',
    waiting = [],
    queue = Promise.resolve(),
    busy = 0,
    pinger = null;
  let hello = '';

  async function readLoop() {
    const dec = new TextDecoder();
    try {
      for (;;) {
        const { value, done } = await reader.read();
        if (done) break;
        buffer += dec.decode(value, { stream: true });
        let i;
        while ((i = buffer.indexOf('\n')) >= 0) {
          const line = buffer.slice(0, i).replace(/\r$/, '');
          buffer = buffer.slice(i + 1);
          const take = waiting.shift();
          if (take) take(line);
        }
      }
    } catch (e) {
      /* the port was closed */
    }
    if (L.port) {
      await L.close();
      if (L.onLost) L.onLost();
    }
  }

  // Waits for the answer line before writing: the answer can come before the write resolves.
  async function exchange(text, ms) {
    if (!writer) throw new Error('not connected');
    const answer = new Promise((resolve, reject) => {
      const t = setTimeout(() => {
        waiting.splice(waiting.indexOf(take), 1);
        reject(new Error('isochron did not answer (' + text.split(' ')[0] + ')'));
      }, ms);
      const take = (line) => {
        clearTimeout(t);
        resolve(line);
      };
      waiting.push(take);
    });
    await writer.write(new TextEncoder().encode(text + '\n'));
    return answer;
  }

  // One command; resolves the text after "OK " (or ''), rejects with the module's reason.
  L.cmd = function (text, ms = 5000) {
    const run = async () => {
      let line = await exchange(text, ms);
      if (line === 'ERR say HELLO first' && !text.startsWith('HELLO ')) {
        const h = await exchange(hello, 4000); // the module ended the session: open it again
        if (!h.startsWith('OK')) throw new Error(h.replace(/^ERR /, ''));
        line = await exchange(text, ms);
      }
      if (line.startsWith('ERR ')) throw new Error(line.slice(4));
      if (!line.startsWith('OK')) throw new Error('unexpected answer: ' + line.slice(0, 80));
      return line.slice(3);
    };
    busy++;
    if (L.onBusy) L.onBusy(true);
    const p = queue.then(run, run).finally(() => {
      busy--;
      if (!busy && L.onBusy) L.onBusy(false);
    });
    queue = p.catch(() => {});
    return p;
  };
  L.json = async (text, ms) => JSON.parse(await L.cmd(text, ms));

  function ping() {
    if (L.port && !busy) L.cmd('PING').catch(() => {});
  }
  function startPing() {
    try {
      pinger = new Worker(
        URL.createObjectURL(
          new Blob(['setInterval(() => postMessage(0), 2000);'], { type: 'text/javascript' }),
        ),
      );
      pinger.onmessage = ping;
    } catch (e) {
      const iv = setInterval(ping, 2000);
      pinger = {
        terminate() {
          clearInterval(iv);
        },
      };
    }
  }

  // Opens the port the user picks and says HELLO; resolves the HELLO answer.
  L.open = async function (version) {
    const port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x16c0 }] });
    await port.open({ baudRate: 115200, bufferSize: 65536 });
    await port.setSignals({ dataTerminalReady: true });
    L.port = port;
    buffer = '';
    waiting = [];
    writer = port.writable.getWriter();
    reader = port.readable.getReader();
    readLoop();
    hello = `HELLO isochron-editor ${version} {"disp_title_ver":"isochron Editor ${version}"}`;
    let h;
    try {
      h = await exchange(hello, 3000);
    } catch (e) {
      await L.close();
      throw new Error('No isochron in USB Serial Mode answered on this port.');
    }
    if (!h.startsWith('OK isochron ')) {
      await L.close();
      throw new Error(h.startsWith('ERR ') ? h.slice(4) : 'This is not isochron.');
    }
    L.info = h.slice(3);
    // the protocol decides the commands: never send one the module does not know
    L.protocol = +((/ protocol (\d+)/.exec(h) || [])[1] || 1);
    L.current = L.protocol >= 2 ? 'CURRENT' : 'ACTIVE';
    L.currentFormat = L.protocol >= 2 ? 'isochron-current' : 'isochron-active';
    startPing();
    return L.info;
  };

  L.close = async function () {
    const p = L.port;
    L.port = null;
    if (pinger) {
      pinger.terminate();
      pinger = null;
    }
    try {
      if (reader) await reader.cancel();
    } catch (e) {}
    try {
      if (reader) reader.releaseLock();
    } catch (e) {}
    try {
      if (writer) writer.releaseLock();
    } catch (e) {}
    reader = writer = null;
    for (const take of waiting.splice(0)) take('ERR not connected');
    try {
      if (p) await p.close();
    } catch (e) {}
  };

  // The Current State: CURRENT from protocol 2 on, ACTIVE before (chosen at HELLO).
  L.readCurrent = () => L.json(L.current);
  L.writeCurrent = (from, preset) =>
    L.cmd(`${L.current} ${JSON.stringify({ format: L.currentFormat, version: 1, from, preset })}`, 10000);

  L.supported = () => 'serial' in navigator;
  if (L.supported())
    navigator.serial.addEventListener('disconnect', (e) => {
      if (e.target === L.port) {
        L.close();
        if (L.onLost) L.onLost();
      }
    });
  return L;
})();
