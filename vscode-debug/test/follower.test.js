'use strict';
const test = require('node:test'), assert = require('node:assert/strict'), net = require('node:net');
const { Follower, machine } = require('../follower.js');
const all = [];
test.afterEach(() => { for (const f of all.splice(0)) f.end(); });
const sleep = (ms) => new Promise((done) => setTimeout(done, ms));

/** A debugger with one machine; what it was asked is kept. */
function setup(type = 'cortex-debug', configuration = { liveWatch: { enabled: true } }, values = { 'oven.state': 'OVEN_STATE_OFF', 'oven.left': '0' }) {
	const asked = [], told = [], said = [], page = { live: 1, send: [] };
	const session = { type, configuration, async customRequest(command, args) {
		asked.push([command, args]);
		if (command === 'stackTrace') return { stackFrames: [{ id: 7 }] };
		if (args?.context === 'repl') { values['oven.state'] = 'OVEN_STATE_TOASTING'; return { result: '' }; }
		return /[eE]valuate/.test(command) ? { result: values[args.expression] ?? '<not there>' } : {};
	} };
	const follower = new Follower(session, { period: 10, say: (t) => said.push(t), report: async (d) => { told.push(d); const { send } = page; page.send = []; return { live: page.live, send }; } });
	all.push(follower);
	follower.request({ type: 'request', command: 'configurationDone' });
	const texts = () => told.flatMap((d) => d.messages).filter((m) => m.type === 'read').map((m) => m.text);
	return { follower, asked, told, said, page, values, texts };
}
const stop = { type: 'event', event: 'stopped', body: { threadId: 1 } };

test('an entry is completed', () => {
	assert.deepEqual(machine({ drawing: 'a/toaster oven.html', variable: "'main.c'::oven" }), { name: 'oven', state: "'main.c'::oven.state", watch: [], trace: '', drawing: 'a/toaster oven.html',
		variable: "'main.c'::oven", dispatch: "toaster_oven_dispatch(&'main.c'::oven, TOASTER_OVEN_%s)" });
});

test('reads when the program stops, and tells what changed', async () => {
	const { follower, told, values, texts } = setup('cortex-debug', {});
	follower.follow([{ drawing: 'oven.html', variable: 'oven', watch: ['oven.left'] }]);
	follower.message(stop); await sleep(20);
	assert.ok(texts().every((t) => t === 'OVEN_STATE_OFF') && texts().length > 0);
	assert.ok(told.some((d) => d.messages.some((m) => m.type === 'variables' && m.vars['oven.left'] === '0')));
	const before = texts().length;
	follower.request({ type: 'request', command: 'next' }); follower.message(stop); await sleep(20);
	assert.equal(texts().length, before, 'nothing is new');
	values['oven.state'] = 'OVEN_STATE_BAKING'; follower.message(stop); await sleep(20);
	assert.equal(texts().at(-1), 'OVEN_STATE_BAKING');
	follower.message({ type: 'event', event: 'terminated' });
	assert.equal(told.at(-1).ended, true);
});

test('the time stands still while the program does', async () => {
	const { follower } = setup();
	follower.message(stop); const at = follower.now; await sleep(40); assert.equal(follower.now, at);
	follower.request({ type: 'request', command: 'continue' }); await sleep(40); assert.ok(follower.now > at + 0.03);
	follower.end();
});

test('cortex-debug reads while the program runs', async () => {
	const { follower, asked, values, texts } = setup();
	follower.follow([{ drawing: 'oven.html', variable: 'oven' }]); await sleep(40);
	values['oven.state'] = '0x8000155 <oven_s_baking>'; await sleep(40);
	assert.equal(texts().at(-1), '0x8000155 <oven_s_baking>');
	assert.ok(asked.some(([c]) => c === 'liveCacheRefresh') && asked.every(([c]) => c !== 'evaluate'));
	follower.end();
});

test('a request that is never answered holds nothing up', async () => {
	const { follower, texts } = setup(), { customRequest } = follower.session;
	let first = true;
	follower.session.customRequest = (...a) => { if (first) { first = false; return new Promise(() => {}); } return customRequest(...a); };
	follower.follow([{ drawing: 'oven.html', variable: 'oven' }]); await sleep(1700);
	assert.equal(texts()[0], 'OVEN_STATE_OFF');
});

test('other debuggers get the frame', async () => {
	const { follower, asked } = setup('cppdbg', {});
	follower.follow([{ drawing: 'oven.html', variable: 'oven' }]); follower.message(stop); await sleep(20);
	assert.equal(asked.find(([c]) => c === 'evaluate')[1].frameId, 7);
	follower.end();
});

test('a page that begins to follow hears everything once more', async () => {
	const { follower, page, told } = setup('cortex-debug', {});
	follower.follow([{ drawing: 'oven.html', variable: 'oven' }]); follower.message(stop); await sleep(20);
	page.live = 2; await sleep(320);
	assert.deepEqual(told.filter((d) => d.messages[0]?.type === 'reset').at(-1).messages.map((m) => m.type), ['reset', 'read']);
	follower.end();
});

test('a click calls the paused program, and only that', async () => {
	const { follower, page, asked, said, texts } = setup();
	follower.follow([{ drawing: 'oven.html', variable: 'oven' }]);
	page.send = ['@oven TOAST']; await sleep(320);
	assert.match(said[0], /pause the program/); assert.ok(!asked.some(([, a]) => a?.context === 'repl'));
	follower.message(stop); page.send = ['@oven TOAST']; await sleep(320);
	assert.equal(asked.find(([, a]) => a?.context === 'repl')[1].expression, 'call (void)oven_dispatch(&oven, OVEN_TOAST)');
	assert.equal(texts().at(-1), 'OVEN_STATE_TOASTING');
	follower.end();
});

test('the text of the program: every event, and the way back', async () => {
	const got = [];
	const program = net.createServer((s) => { s.on('error', () => {}); s.on('data', (d) => got.push(String(d))); s.write('hello\n@oven off TO'); setTimeout(() => s.write('AST toasting\r\n'), 10); }).listen(0, '127.0.0.1');
	await new Promise((done) => program.once('listening', done));
	const { follower, page, told, asked } = setup();
	follower.follow([{ drawing: 'oven.html', variable: 'kitchen', trace: `127.0.0.1:${program.address().port}` }]); await sleep(80);
	assert.deepEqual(told.flatMap((d) => d.messages).find((m) => m.type === 'text'), { type: 'text', text: '@oven off TOAST toasting', machine: 'kitchen' });
	assert.ok(!asked.some(([c]) => /valuate/.test(c)));
	page.send = ['@kitchen STOP']; await sleep(320); assert.deepEqual(got, ['@oven STOP\n']);
	follower.end(); program.close();
});
