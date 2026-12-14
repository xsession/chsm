// Follows state machines through one debug session: reads their states when the program stops and, where the debugger can,
// while it runs. No VS Code in here (test/follower.test.js).
'use strict';
const net = require('node:net');

const RUNS = new Set(['continue', 'next', 'stepIn', 'stepOut', 'stepBack', 'reverseContinue', 'configurationDone']);
const LINE = /@\S+\s+\S+\s+\S+\s+\S+/;
const PATIENCE = 1500;                                    // ms: for an answer of the debugger
const BEAT = 250;                                          // ms: how often CHSM is asked whether a click wants something

/** An entry of the setting chsm.debug.machines, complete. */
function machine(entry) {
	const drawing = entry.drawing.replace(/^.*[/\\]/, '').replace(/\.\w+$/, '').replace(/\W/g, '_');
	const signal = `${drawing.toUpperCase()}_%s`;
	return { name: entry.variable.replace(/^.*::/, ''), state: `${entry.variable}.state`, watch: [], trace: '',
		dispatch: `${drawing}_dispatch(&${entry.variable}, ${signal})`, ...entry };
}

class Follower {
	/** session: {type, configuration, customRequest}; report({messages, t, running, ended}) tells CHSM and gives its answer;
	 *  say(text) tells the user; shown(name, text) is for a status bar. */
	constructor(session, { report, say = () => {}, shown = () => {}, period = 50 }) {
		Object.assign(this, { session, report, say, shown, period, machines: [], running: false, ended: false, time: 0, since: performance.now() });
		this.seen = new Map();                                 // what was told: key -> message
		this.texts = new Set();                                // machines whose program tells its events: not read
		this.ports = new Map();
		this.number = this.told = this.missed = 0;
		this.cortex = session.type === 'cortex-debug';
	}

	/** Seconds that the program ran. */
	get now() { return this.time + (this.running ? (performance.now() - this.since) / 1000 : 0); }

	turn(running) {
		this.time = this.now;
		this.since = performance.now();
		this.running = running;
	}

	follow(entries) {
		this.machines = entries.map(machine);
		for (const { trace } of this.machines) if (trace && !this.ports.has(trace)) this.listen(trace);
		if (this.machines.length && !this.timer) this.beat();
		if (!this.running && this.thread !== undefined) this.stopped();
	}

	// what passes between VS Code and the debugger ---------------------------------------------------------------
	request(m) {
		if (m.type === 'request' && RUNS.has(m.command)) this.turn(true);
	}

	message(m) {
		if (m.type === 'response' && !m.success && RUNS.has(m.command)) this.turn(false);
		if (m.type !== 'event') return;
		if (m.event === 'continued') this.turn(true);
		if (m.event === 'stopped') { this.turn(false); this.thread = m.body?.threadId; this.stopped(); }
		if (m.event === 'output' && this.machines.length) for (const line of String(m.body?.output ?? '').split('\n')) this.text(line);
		if (m.event === 'terminated' || m.event === 'exited') this.end();
	}

	/** A line that the program wrote. */
	text(line, trace = '') {
		const found = LINE.exec(line);
		if (!found) return;
		const [own, , , to] = found[0].slice(1).split(/\s+/), from = trace && this.machines.filter((m) => m.trace === trace);
		const m = from?.length === 1 ? from[0] : this.machines.find((x) => x.name.toLowerCase() === own.toLowerCase()), name = m?.name || own;
		if (m) m.own = own;                                  // the name that the program knows
		this.texts.add(name.toLowerCase());
		this.shown(name, to);
		this.tell([{ type: 'text', text: found[0], machine: name }]);
	}

	/** The text of an emulated UART, or of RTT; tried again until there is one. */
	listen(address) {
		if (this.ended) return;
		const [, host, port] = /^(?:(.*):)?(\d+)$/.exec(address) || [];
		if (!port) { this.say(`CHSM: "${address}" is not host:port`); return; }
		const socket = net.connect({ host: host || 'localhost', port: +port });
		let rest = '';
		this.ports.set(address, socket);
		socket.setEncoding('utf8');
		socket.on('data', (data) => { const lines = (rest + data).split('\n'); rest = lines.pop().slice(-4096); lines.forEach((line) => this.text(line, address)); });
		socket.on('error', () => {});
		socket.on('close', () => { if (!this.ended) setTimeout(() => this.listen(address), 500); });
	}

	// reading ---------------------------------------------------------------------------------------------------
	reads(m) { return !m.trace && !this.texts.has(m.name.toLowerCase()); }

	async stopped() {
		const args = { context: 'watch' };
		if (!this.cortex && this.thread !== undefined) {       // others want the frame in which a name is looked up
			const trace = await this.ask('stackTrace', { threadId: this.thread, startFrame: 0, levels: 1 });
			args.frameId = trace?.stackFrames?.[0]?.id;
		}
		await this.read((expression) => this.ask('evaluate', { expression, ...args }));
	}

	async live() {
		if (!this.cortex || !this.session.configuration?.liveWatch?.enabled) return;
		await this.ask('liveCacheRefresh', { deleteAll: false });
		const found = await this.read((expression) => this.ask('liveEvaluate', { expression, context: 'hover' }));
		this.missed = found ? 0 : this.missed + 1;
	}

	async ask(command, args) {
		let timer = 0;
		const late = new Promise((done) => { timer = setTimeout(done, PATIENCE); });      // what is asked too early is never answered
		try { return await Promise.race([this.session.customRequest(command, args), late]); } catch { return undefined; } finally { clearTimeout(timer); }    // busy, or not in this frame
	}

	/** Reads every machine and tells what is new. Whether anything could be read. */
	async read(evaluate) {
		const fresh = [];
		let found = false;
		for (const m of this.machines) {
			if (this.reads(m)) {
				const text = (await evaluate(m.state))?.result;
				if (typeof text === 'string' && text && !text.startsWith('<')) {
					found = true;
					if (this.put(`state ${m.name}`, { type: 'read', machine: m.name, text })) { fresh.push(this.seen.get(`state ${m.name}`)); this.shown(m.name, text.replace(/^.*<(.*?)(\+\d+)?>.*$/, '$1')); }
				}
			}
			if (!m.watch.length) continue;
			const vars = {};
			for (const expression of m.watch) { const { result } = (await evaluate(expression)) || {}; if (typeof result === 'string') vars[expression] = result; }
			if (this.put(`watch ${m.name}`, { type: 'variables', machine: m.name, vars })) fresh.push(this.seen.get(`watch ${m.name}`));
		}
		if (fresh.length) await this.tell(fresh);
		return found;
	}

	put(key, message) {
		const same = JSON.stringify(this.seen.get(key)) === JSON.stringify(message);
		this.seen.set(key, message);
		return !same;
	}

	/** Reads while the program runs; asks what the page wants. */
	async beat() {
		if (this.ended) return;
		const begin = performance.now();
		if (this.running && !this.reading) {                   // a debugger that does not answer holds nothing else up
			this.reading = true;
			this.live().finally(() => { this.reading = false; });
		}
		if (performance.now() - this.told > BEAT) await this.tell([]);
		this.timer = setTimeout(() => this.beat(), Math.max(5, this.period - (performance.now() - begin)));
	}

	// CHSM ---------------------------------------------------------------------------------------------------------
	async tell(messages) {
		this.told = performance.now();
		const answer = await this.report({ messages, t: this.now, running: this.running, ended: this.ended });
		if (!answer || this.ended) return;
		const begins = answer.live !== this.number;
		this.number = answer.live;
		const more = begins && answer.live && await this.report({ messages: [{ type: 'reset' }, ...this.seen.values()], t: this.now, running: this.running, ended: false });
		for (const text of [...answer.send || [], ...more?.send || []]) await this.send(text);
	}

	/** A click on a transition: the line to the program, or a call in the paused one. */
	async send(text) {
		const [, name, signal] = /^@(\S+) (\w+)$/.exec(text) || [];
		const m = this.machines.find((x) => x.name.toLowerCase() === name?.toLowerCase());
		if (!m) return;
		const port = this.ports.get(m.trace);
		if (port) {
			port.write(`@${m.own || m.name} ${signal}\n`);
			if (!this.running) this.say(`CHSM: ${signal} was sent; ${m.name} handles it when the program goes on.`);
			return;
		}
		if (this.running) { this.say(`CHSM: pause the program, then click: ${signal} is a call of ${m.dispatch.replace('%s', signal)}.`); return; }
		const call = `call (void)${m.dispatch.replace('%s', signal)}`, { type } = this.session;
		try {
			await this.session.customRequest('evaluate', { expression: type === 'cppdbg' ? `-exec ${call}` : /lldb/.test(type) ? call.replace('call', 'expression --') : call, context: 'repl', frameId: undefined });
		} catch (error) { this.say(`CHSM: ${error.message}`); }
		await this.stopped();
	}

	end() {
		if (this.ended) return;
		this.turn(false);
		this.ended = true;
		clearTimeout(this.timer);
		for (const socket of this.ports.values()) socket.destroy();
		if (this.machines.length) this.report({ messages: [], t: this.now, running: false, ended: true });
	}
}

module.exports = { Follower, machine };
