// The tabs of the panel: Edit, Check, Simulate, Code, Live.
import { HostError, call, listen, silence } from './host.js';
import { percent, times } from './overlay.js';
import { Trail, reading, seconds } from './trail.js';

const $ = (id) => document.getElementById(id);
/** h('div.line', {onclick}, ...children): an element; texts are never read as HTML. */
export function h(tag, attributes = {}, ...children) {
	const [name, ...classes] = tag.split('.'), e = document.createElement(name);
	if (classes.length) e.className = classes.join(' ');
	for (const [k, v] of Object.entries(attributes)) {
		if (v === undefined || v === null || v === false) continue;
		if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
		else if (k === 'value' || k === 'checked') e[k] = v;
		else e.setAttribute(k, v === true ? '' : v);
	}
	e.append(...children.flat().filter((c) => c !== null && c !== undefined && c !== false));
	return e;
}

export class Panels {
	constructor(editor, start) {
		this.editor = editor;
		this.start = start;
		this.language = (localStorage.getItem('chsm.target') || 'c').replace(/^crf$/, 'c');   // C is one language with two kinds of machine
		this.run = null;
		this.live = { status: null, source: '', machine: '', machines: new Set(), vars: {}, log: [], strange: new Set() };
		this.answers = {};
		this.open = new Set();
	}

	show(tab = this.tab || 'edit') {
		this.tab = tab;
		for (const b of document.querySelectorAll('[data-tab]')) b.setAttribute('aria-selected', b.dataset.tab === tab);
		for (const b of document.querySelectorAll('.body')) b.classList.toggle('shown', b.id === `tab-${tab}`);
		return this[{ live: 'live_tab', run: 'run_tab' }[tab] || tab]();
	}

	// edit ---------------------------------------------------------------------------------------------
	/** One field that becomes an edit when it is left. */
	field(title, value, put, { rows, note } = {}) {
		const input = h(rows ? 'textarea' : 'input', { value, spellcheck: 'false', rows, onchange: () => put(input.value) });
		if (!rows) input.addEventListener('keydown', (e) => { if (e.key === 'Enter') input.blur(); });
		return h('label', {}, title, input, note && h('p', {}, note));
	}

	edit() {
		const { editor } = this, { data } = editor.model, { type, id, line } = editor.selection, box = $('tab-edit');
		if (box.contains(document.activeElement) && document.activeElement.matches('input, textarea') && !this.force) { this.stale = true; return; }
		this.stale = false;
		const out = [];
		if (type === 'state' && data.states[id]) {
			const s = data.states[id];
			out.push(this.field('Name of the state', s.title, (v) => editor.edit({ do: 'rename', state: id, title: v })),
				this.field('What it does', s.text.join('\n'), (v) => editor.edit({ do: 'set_text', state: id, text: v }),
					{ rows: Math.max(4, s.text.length + 1), note: 'entry/ f()   exit/ f()   SIGNAL [guard()]/ action()' }),
				h('div.line', {}, h('button', { onclick: () => editor.edit({ do: 'set_initial', state: id }) }, 'Begin here'),
					h('button', { onclick: () => editor.edit({ do: 'add_state', parent: id }) }, 'Add a substate'), h('button', { onclick: () => editor.remove() }, 'Delete')));
			out.push(...this.functions(s.text.join('\n')));
		} else if (type === 'transition' && data.transitions[id]) {
			const t = data.transitions[id];
			const name = (end) => { const s = data.states[data.connectors[t[end]]?.parent]; return s?.type === 'initial' ? '●' : s?.title || '?'; };
			out.push(h('p', {}, `${name('start')} → ${name('end')}`), this.field('Signal, guard, action', t.label, (v) => editor.edit({ do: 'set_label', transition: id, label: v }),
				{ note: 'SIGNAL [guard()]/ action()   or   SIGNAL/ {one(); two()}' }),
			h('div.line', {}, h('button', { onclick: () => editor.edit({ do: 'to_internal', transition: id }) }, 'Make it internal'), h('button', { onclick: () => editor.remove() }, 'Delete')),
			...this.functions(t.label));
		} else if (type === 'row') {
			out.push(this.field('Signal, guard, action', editor.rowText(id, line), (v) => editor.edit({ do: 'set_row', state: id, line, text: v }), { rows: 3 }),
				h('div.line', {}, h('button', { onclick: () => editor.remove() }, 'Delete')), ...this.functions(editor.rowText(id, line)));
		} else if (type === 'name') {
			out.push(...this.names([id], true));
		} else {
			out.push(this.field('Name of the machine', editor.name, (v) => { editor.name = v.trim() || 'machine'; editor.changed(); }),
				this.field('Variables, as in C', data.variables || '', (v) => { data.variables = v; editor.changed(); }, { rows: 4, note: 'uint16_t count = 0;  // the functions use them as self->count' }),
				h('h3', {}, 'Functions'), ...this.names(this.all()));
		}
		box.replaceChildren(...out);
	}

	all() {
		const { data } = this.editor.model;
		const text = [...Object.values(data.states).map((s) => `${s.text.join('\n')}\n${s.title}`), ...Object.values(data.transitions).map((t) => t.label)].join('\n');
		return [...new Set([...text.matchAll(/([A-Za-z_]\w*)\s*\(/g)].map((m) => m[1]))].sort();
	}

	functions(text) {
		const names = [...new Set([...text.matchAll(/([A-Za-z_]\w*)\s*\(/g)].map((m) => m[1]))];
		return names.length ? [h('h3', {}, 'Functions'), ...this.names(names)] : [];
	}

	/** What a function does (C) and what it is for (a comment). */
	names(list, open = false) {
		const { editor } = this, { data } = editor.model;
		if (!list.length) return [h('p', {}, 'None yet: an action like lamp_on() makes one.')];
		return list.map((raw) => {
			const name = raw.replace(/\(\)$/, ''), is_function = raw.endsWith('()') || this.all().includes(name), note = is_function ? `${name}()` : name;
			const d = h('details', { open: open || this.open.has(name), ontoggle: () => (d.open ? this.open.add(name) : this.open.delete(name)) },
				h('summary', {}, is_function ? `${name}()` : name, ' ', h('small', {}, data.code?.[name] ? '' : data.notes[note] || '')),
				h('div', {}, is_function && this.field('C', data.code?.[name] || '', (v) => {
					data.code ??= {};
					if (v.trim()) data.code[name] = v; else delete data.code[name];
					editor.changed();
				}, { rows: 4, note: 'self->count++;   a guard: return self->count > 3;   parameters in a first line: (uint16_t limit)' }),
				this.field('Comment', data.notes[note] || '', (v) => { data.notes[note] = v; editor.changed(); })));
			return d;
		});
	}

	// check --------------------------------------------------------------------------------------------
	async check() {
		const { editor } = this;
		const { problems } = await call('check', { model: editor.model.data });
		editor.marks = new Map(problems.filter((p) => p.object).reverse().map((p) => [p.object, p.level]));
		const errors = problems.filter((p) => p.level === 'error').length, badge = $('count');
		badge.hidden = !problems.length;
		badge.textContent = problems.length;
		badge.classList.toggle('error', errors > 0);
		editor.linear.render();
		$('tab-check').replaceChildren(...(problems.length ? problems.map((p) => h(`button.problem.${p.level}`, { onclick: () => {
			if (p.object) editor.select({ type: p.object in editor.model.data.transitions ? 'transition' : 'state', id: p.object }, true);
		} }, p.message)) : [h('p', {}, 'Nothing is wrong with this machine.')]));
	}

	// simulate -------------------------------------------------------------------------------------------
	async begin() {
		if (this.live.status) { silence(); this.live.status = null; await call('live_stop'); }
		this.run = await call('simulate', { model: this.editor.model.data, answers: this.answers });
		await this.track();
		this.ran();
	}

	async send(signal) {
		if (!this.run) await this.begin();
		this.run = await call('send', { id: this.run.id, signal, answers: this.answers });
		this.ran();
	}

	/** Whether a click takes a transition: then it does not move or split its line. */
	get firing() { return !!(this.run || (this.live.status && this.armed)); }

	/** The transitions that a click takes now, with their signals: those of the simulation, or of a running system. */
	get ways() {
		if (this.run) return this.run.ways;
		const { trail } = this.editor.overlay, ways = {};
		if (!this.live.status || !this.armed || !trail?.leaf) return ways;
		for (const [key, list] of Object.entries(trail.map.moves)) { const [from, signal] = key.split(' '); if (from === trail.leaf && signal) for (const id of list) ways[id] = signal; }
		return ways;
	}

	/** A click on a transition, or on a row of the outline with a signal but no arrow. Whether it was more than a selection. */
	clicked({ transition, signal, state }) {
		const { run, live, editor } = this, { ways } = this, leaf = editor.model.data.states[editor.running.active[0]]?.title;
		if (!leaf || (!run && !this.armed)) return false;
		if (transition ? !(transition in ways) : !signal || !editor.running.active.includes(state)) {
			if (transition) editor.say(`The machine is in ${leaf}: this transition does not leave from there`);
			return false;
		}
		editor.guard(async () => {
			if (run) {
				this.run = transition ? await call('fire', { id: run.id, transition, answers: this.answers }) : await call('send', { id: run.id, signal, answers: this.answers });
				this.ran();
				return;
			}
			const { sent } = await call('live_send', { text: `@${live.machine || editor.name} ${transition ? ways[transition] : signal}` });
			if (!sent) editor.say('This connection can only read. Events need a program that reads its serial port, or a debug session.', true);
		});
		return true;
	}

	stop() {
		this.run = null;
		this.untrack();
		this.show('run');
	}

	ran() {
		const { run, editor } = this, { trail } = editor.overlay, now = performance.now() / 1000;
		const from = trail.leaf;
		trail.tick(now);
		trail.move(now, run.state, { from: from || '-', signal: from ? run.log.findLast((e) => e.kind === 'signal')?.name : '-' });
		clearInterval(this.beat);
		this.beat = setInterval(() => (this.run ? trail.tick(performance.now() / 1000) : clearInterval(this.beat)), 400);
		if (run.transition) editor.overlay.fly(run.transition);
		this.running(run.state, run.transition);
		this.show('run');
	}

	async run_tab() {
		const { run, editor } = this, go = (f) => () => editor.guard(f), box = $('tab-run');
		if (!run) {
			const text = editor.text(), result = await call('test', { model: editor.model.data });
			if (this.run || this.tab !== 'run' || editor.text() !== text) return;                 // something else has begun meanwhile
			editor.overlay.cover(this.covered && result.tests.length ? result : null);
			box.replaceChildren(h('p', {}, 'Runs the machine in the same order as the generated code. Functions with C in the drawing run it; the others are only listed.'),
				h('div.line', {}, h('button.primary', { onclick: go(() => this.begin()) }, 'Start')), ...this.tests(result));
			return;
		}
		editor.overlay.cover(null);
		const titles = [...run.active].reverse().map((id) => editor.model.data.states[id]?.title || id);
		const log = h('ol.log', {}, run.log.map((e) => h(`li.${e.kind}${e.answer === false ? '.no' : ''}`, {}, {
			signal: () => `▸ ${e.name}`, state: () => `→ ${e.name}`, call: () => `${e.name}(${e.parameters})`, guard: () => `${e.name}(${e.parameters}) ${e.answer ? 'yes' : 'no'}`,
		}[e.kind]())));
		const variables = Object.entries(run.variables);
		box.replaceChildren(...[h('div.line', {}, h('button', { onclick: go(() => this.begin()) }, 'Start again'), h('button', { onclick: () => this.stop() }, 'Stop'),
				!this.playing && h('button', { title: 'Keeps these events, and what the machine did at each, in the drawing. They are run again after every change', onclick: () => this.naming(box) }, 'Keep as a test')),
			h('div.path', {}, titles.map((t) => h('span', {}, t))),
			h('p', {}, 'Click on a transition to take it, whatever its guard says. The ones that can be taken now stand out.'), h('h3', {}, 'Send an event'), h('div.signals', {}, run.signals.map((s) => h(`button${run.enabled.includes(s) ? '' : '.off'}`,
				{ onclick: go(() => this.send(s)), title: run.enabled.includes(s) ? '' : 'not handled in this state' }, s))),
			run.guards.length && h('h3', {}, 'Guards answer'), ...run.guards.map((g) => h('label.switch', {}, h('input', { type: 'checkbox', checked: !!this.answers[g],
				onchange: (e) => { this.answers[g] = e.target.checked; } }), g)),
			variables.length && h('h3', {}, 'Variables'), variables.length && h('table', {}, variables.map(([k, v]) => h('tr', {}, h('td', {}, k), h('td', {}, String(v))))),
			h('h3', {}, 'What happened'), log].filter(Boolean));
		log.scrollTop = log.scrollHeight;
	}

	// saved tests ----------------------------------------------------------------------------------------
	/** Asks for the name of the run that becomes a test. */
	naming(box) {
		const { editor } = this, all = editor.model.data.tests ??= [], input = h('input', { value: `Test ${all.length + 1}`, 'aria-label': 'Name of the test' });
		const keep = () => editor.guard(async () => {
			const { test } = await call('record', { id: this.run.id, name: input.value }), tests = editor.model.data.tests ??= [], old = tests.findIndex((t) => t.name === test.name);
			if (old >= 0 && !confirm(`There is a test ${test.name} already. Replace it?`)) return;
			if (old >= 0) tests[old] = test; else tests.push(test);
			editor.changed();
			this.stop();
			editor.say(`${test.name} is kept in the drawing; save it to keep the file`);
		});
		input.addEventListener('keydown', (e) => { if (e.key === 'Enter') keep(); if (e.key === 'Escape') this.show('run'); });
		box.firstElementChild.replaceWith(h('div.line', {}, input, h('button.primary', { onclick: keep }, 'Keep'), h('button', { onclick: () => this.show('run') }, 'Cancel')));
		input.select();
	}

	tests(result) {
		const { editor } = this, { data } = editor.model, all = data.tests || [];
		if (!all.length) return [h('h3', {}, 'Tests'), h('p', {}, 'None yet. Start, send the events, then Keep as a test: they are run again after every change of the drawing.')];
		const taken = (part) => `${part.all - part.missing.length} of ${part.all}`;
		const change = (f) => () => { f(); editor.changed(); };
		return [h('h3', {}, result.failed ? `Tests: ${result.failed} of ${all.length} fail` : `Tests: ${all.length === 1 ? 'it passes' : `all ${all.length} pass`}`),
			...all.map((test, i) => {
				const { ok, message, step } = result.tests[i];
				return h(`details.test.${ok ? 'good' : 'bad'}`, { open: !ok || this.open.has(`test ${i}`), ontoggle: (e) => (e.target.open ? this.open.add(`test ${i}`) : this.open.delete(`test ${i}`)) },
					h('summary', {}, test.name, ' ', h('small', {}, ok ? 'passes' : 'fails')),
					h('div', {}, !ok && h('p.wrong', {}, message),
						h('ol.log', {}, test.steps.map((s, n) => h(`li${n === step ? '.failed' : ''}`, {}, `${s.send ? `▸ ${s.send}` : 'start'}${s.yes?.length ? `  [${s.yes.join(', ')}]` : ''} → ${s.state}`))),
						h('label.switch', {}, h('input', { type: 'checkbox', checked: test.compare !== 'state', onchange: (e) => change(() => { test.compare = e.target.checked ? 'all' : 'state'; })() }), 'Compare actions and variables too'),
						h('div.line', {}, h('button', { title: 'Runs it step by step in the drawing', onclick: () => editor.guard(() => this.play(test)) }, 'Play'),
							!ok && h('button', { title: 'What the machine does now is right: the test expects it from now on', onclick: () => editor.guard(async () => {
								const now = await call('expect', { model: data, test });
								data.tests[i] = now.test;
								editor.changed();
							}) }, 'Expect this from now on'),
							h('button', { onclick: change(() => data.tests.splice(i, 1)) }, 'Delete'))));
			}),
			h('p', {}, `The passing tests were in ${taken(result.states)} states and took ${taken(result.transitions)} transitions. Internal events are not counted.`),
			h('label.switch', {}, h('input', { type: 'checkbox', checked: !!this.covered, onchange: (e) => { this.covered = e.target.checked; editor.overlay.cover(this.covered ? result : null); } }), 'Show on the drawing: green was tested, dashed red was not')];
	}

	async play(test) {
		const before = this.answers;
		this.playing = true;
		try {
			for (const [n, step] of test.steps.entries()) {
				if (n && !this.run) break;                                // stopped
				this.answers = Object.fromEntries((step.yes || []).map((g) => [g, true]));
				if (n) await this.send(step.send); else await this.begin();
				await new Promise((done) => { setTimeout(done, 600); });
			}
		} finally {
			this.playing = false;
			this.answers = before;
			if (this.run) await this.show('run');
		}
	}

	// code -----------------------------------------------------------------------------------------------
	async code() {
		const { editor, start } = this, box = $('tab-code');
		const { crf, ...languages } = { ...start.targets, c: 'C', qmodel: 'QModel (QP, QM)' };
		const choice = h('select', { 'aria-label': 'Language', onchange: () => { this.language = choice.value; localStorage.setItem('chsm.target', this.language); this.file = ''; editor.guard(() => this.code()); } },
			Object.entries(languages).map(([k, t]) => h('option', { value: k, selected: k === this.language }, t)));
		choice.value = this.language;
		const kind = editor.model.data.kind || editor.kind || 'simple', target = this.language === 'c' ? start.kinds[kind].target : this.language;
		const kinds = this.language === 'c' && h('div.kind', {}, h('div.segments', { role: 'radiogroup', 'aria-label': 'Kind of machine' }, Object.entries(start.kinds).map(([k, { title }]) =>
			h('button', { role: 'radio', 'aria-checked': String(k === kind), onclick: () => { if (k !== kind) { editor.model.data.kind = k; this.file = ''; editor.changed(); } } }, title))),
			h('p', {}, start.kinds[kind].help));
		const turn = this.turn = (this.turn || 0) + 1;
		let files = {}, problem = '';
		try {
			({ files } = await call('generate', { model: editor.model.data, name: editor.name, target }));
		} catch (error) {
			if (!(error instanceof HostError)) throw error;
			problem = error.message;
		}
		if (turn !== this.turn) return;                    // a newer one is on its way
		const names = Object.keys(files), name = names.includes(this.file) ? this.file : names[0];
		const where = h('input', { value: this.folder ?? (editor.path ? editor.path.replace(/[^/\\]*$/, '') : ''), 'aria-label': 'Folder', placeholder: 'folder' });
		const write = async () => {
			this.folder = where.value;
			const { written, missing } = await call('write', { model: editor.model.data, name: editor.name, target, folder: where.value });
			const yours = Object.entries(missing).map(([file, names]) => `${file} is yours and has no ${names.join(', ')} yet`);
			editor.say([`Written:`, ...written, ...yours].join('\n'), yours.length > 0);
		};
		const jobs = async () => { await editor.save(); editor.say(`Written:\n${(await call('run', { model: editor.model.data, path: editor.path })).written.join('\n')}`); };
		const old = box.querySelector('.code')?.scrollTop;
		box.replaceChildren(...[h('div.line', {}, choice), kinds, editor.jobs.length && h('div.line', {}, h('button.primary', { onclick: () => editor.guard(jobs) }, `Run the jobs of the project (${editor.jobs.length})`)),
			problem ? h('p', {}, problem) : h('div.chips', {}, names.map((n) => h('button', { 'aria-pressed': n === name, onclick: () => { this.file = n; this.code(); } }, n))),
			!problem && h('pre.code', { tabindex: 0 }, files[name]),
			!problem && h('div.line', {}, where, h('button', { onclick: () => editor.guard(write) }, 'Write the files'),
				h('button', { onclick: () => navigator.clipboard?.writeText(files[name]).then(() => editor.say('Copied')) }, 'Copy'))].filter(Boolean));
		if (old) box.querySelector('.code')?.scrollTo(0, old);
	}

	// live -----------------------------------------------------------------------------------------------
	/** A new trail for the machine as it is drawn now; the views show it. */
	async track() {
		const { editor } = this, map = await call('live_map', { model: editor.model.data });
		this.titles = new Map(Object.entries(editor.model.data.states).filter(([, s]) => s.type === 'normal').map(([id, s]) => [s.title, id]));
		editor.overlay.follow(new Trail(map));
		this.drawn = editor.text();
		return editor.overlay.trail;
	}

	/** The drawing has changed: a simulation ends; a running system goes on and is read with the new drawing. */
	halt() {
		if (this.editor.text() === this.drawn) return;     // only touched
		if (this.live.status) { this.editor.guard(() => this.track()); return; }
		if (!this.run && !this.editor.overlay.trail) return;
		this.run = null;
		this.untrack();
	}

	untrack() {
		this.editor.overlay.follow(null);
		this.running('', '');
	}

	/** Marks a state, with those around it, and the transition that led there. */
	running(leaf, transition) {
		const { editor } = this, { states } = editor.model.data, active = [];
		for (let at = this.titles?.get(leaf); at && at !== '__top__'; at = states[at]?.parent) active.push(at);
		editor.running = { active, transition };
		editor.mark();
	}

	/** Connects to a running system; a host program may call it too, for one ``machine`` of those that report. */
	async follow(name, options = {}, machine = '') {
		const { live } = this;
		live.source = name;
		this.armed = false;                                // it acts on a real system: to be allowed each time
		localStorage.setItem('chsm.source', name);
		localStorage.setItem(`chsm.source.${name}`, JSON.stringify(options));
		this.run = null;
		await this.track();
		live.status = await call('live_start', { source: name, options });
		Object.assign(live, { machine, fixed: !!machine, machines: new Set(), vars: {}, log: [], strange: new Set() });
		listen((batch) => this.heard(batch));
		await this.show('live');
	}

	async live_tab() {
		const { live, editor } = this, { status } = live, box = $('tab-live');
		live.offer ??= await call('live_sources');
		const { sources, ports } = live.offer;
		const wanted = live.source || localStorage.getItem('chsm.source'), name = wanted in sources ? wanted : Object.keys(sources)[0];
		const kept = JSON.parse(localStorage.getItem(`chsm.source.${name}`) || '{}'), inputs = {};
		const choice = h('select', { disabled: !!status, onchange: () => { live.source = choice.value; localStorage.setItem('chsm.source', live.source); editor.guard(() => this.live_tab()); } },
			Object.entries(sources).map(([k, s]) => h('option', { value: k }, s.title)));
		choice.value = name;
		const ask = sources[name].fields.map((f) => {
			const list = f.name === 'device' ? ports : f.choices;
			inputs[f.name] = h('input', { value: kept[f.name] ?? (f.value || list?.[0] || f.value), placeholder: f.hint, disabled: !!status, spellcheck: 'false', list: list ? `offer-${f.name}` : null });
			return h('label', {}, f.title, inputs[f.name], list && h('datalist', { id: `offer-${f.name}` }, list.map((v) => h('option', { value: v }))), f.hint && h('p', {}, f.hint));
		});
		const begin = () => this.follow(name, Object.fromEntries(Object.entries(inputs).map(([k, i]) => [k, i.value.trim()])));
		const end = async () => { silence(); live.status = null; await call('live_stop'); this.untrack(); await this.live_tab(); };
		const arm = h('label.switch', {}, h('input', { type: 'checkbox', checked: !!this.armed, onchange: (e) => { this.armed = e.target.checked; editor.mark(); } }), 'A click on a transition sends its event to the system');
		live.now = h('div.now');
		box.replaceChildren(h('p', {}, 'Shows where a running system is: a real one, or an emulated one. Its program writes a line like ', h('code', {}, '@lamp off SWITCH on'), ' for each event; C code does so with ', h('code', {}, `-D${editor.name.replace(/\W/g, '_').toUpperCase()}_TRACE`), '.'),
			h('label', {}, 'From', choice), ...ask, h('div.line', {}, h('button.primary', { onclick: () => editor.guard(status ? end : begin) }, status ? 'Disconnect' : 'Connect')), status && arm, live.now);
		this.live_now();
	}

	/** The part of the tab that changes all the time. */
	live_now() {
		const { live, editor } = this, { status } = live, { trail } = editor.overlay;
		if (!live.now || this.tab !== 'live') return;
		if (!status) { live.now.replaceChildren(); return; }
		const heat = trail.heat(), states = [...heat.states].sort((a, b) => b[1].share - a[1].share);
		const table = [...heat.transitions].sort((a, b) => b[1] - a[1]), name = (id, end) => { const { data } = editor.model; return data.states[data.connectors[data.transitions[id][end]].parent]?.title; };
		live.now.replaceChildren(...[h(`p.state-of${status.error ? '.error' : status.connected ? '.ok' : ''}`, {}, status.error || (status.connected ? 'Connected' : 'Waits for the system to connect')),
			status.lost > 0 && h('p', {}, `${status.lost} messages came too fast and are missing.`),
			live.machines.size > 1 && !live.fixed && h('label', {}, 'Machine', (() => { const s = h('select', { onchange: () => { live.machine = s.value; trail.clear(); } }, [...live.machines].map((m) => h('option', { value: m, selected: m === live.machine }, m))); return s; })()),
			live.strange.size && h('p', {}, `Not in this drawing: ${[...live.strange].slice(0, 5).join(', ')}`),
			trail.leaf && h('div.path', {}, editor.running.active.map((id) => h('span', {}, editor.model.data.states[id]?.title)).reverse()),
			trail.leaf && h('p', {}, `${seconds(trail.now - trail.since)} here, ${trail.moves} movements in ${seconds(heat.span)}`),
			states.length && h('h3', {}, 'States, average since the start'), states.length && h('table', {}, h('tr', {}, ['', 'time', 'visits', 'mean stay'].map((t) => h('th', {}, t))),
				states.map(([n, s]) => h('tr', {}, h('td', {}, n), h('td', {}, percent(s.share)), h('td', {}, s.visits), h('td', {}, seconds(s.time / Math.max(1, s.visits)))))),
			table.length && h('h3', {}, 'Transitions'), table.length && h('table', {}, table.slice(0, 40).map(([id, n]) => h('tr', {}, h('td', {}, `${name(id, 'start')} → ${name(id, 'end')}  ${editor.model.data.transitions[id].label.split(/[[/]/)[0].trim()}`), h('td', {}, times(n))))),
			Object.keys(live.vars).length && h('h3', {}, 'Variables'), Object.keys(live.vars).length && h('table', {}, Object.entries(live.vars).map(([k, v]) => h('tr', {}, h('td', {}, k), h('td', {}, JSON.stringify(v))))),
			live.log.length && h('h3', {}, 'Last events'), live.log.length && h('ol.log', {}, live.log.slice(-60).reverse().map((t) => h('li', {}, t)))].filter(Boolean));
	}

	heard(batch) {
		const { live, editor } = this, { trail } = editor.overlay;
		if (!live.status || !trail) return;
		const known = (name) => this.titles.has(name), own = editor.name.replace(/\W/g, '_').toLowerCase();
		let last = '';
		const went = new Set(), before = trail.leaf;
		for (const m of batch) {
			if (m.type === 'status') { live.status = m; continue; }
			if (m.machine) {
				live.machines.add(m.machine);
				if (!live.fixed && (!live.machine || (live.machine.toLowerCase() !== own && m.machine.toLowerCase() === own))) { if (live.machine && live.machine !== m.machine) trail.clear(); live.machine = m.machine; }
				if (m.machine !== live.machine) continue;
			}
			if (m.type === 'variables') live.vars = m.vars || {};
			else if (m.type === 'reset') trail.clear();
			else if (m.type === 'event') live.log.push(`${m.name} ${m.data ?? ''}`);
			const found = reading(m, trail.map, known);
			if (!found) { if (m.type === 'move' && live.strange.size < 20) live.strange.add(m.to); continue; }
			const was = trail.leaf, ids = trail.move(m.t ?? trail.now, found.to, found);
			const at = seconds(m.t ?? trail.now);
			if (found.signal && found.signal !== '-') live.log.push(`${at}  ${found.signal}  ${found.from === found.to || !found.from ? found.to : `${found.from} → ${found.to}`}`);
			else if (found.to !== was) live.log.push(`${at}  ${was ? `${was} → ` : ''}${found.to}`);
			if (ids.length) { [last] = ids; if (went.size < 8) went.add(last); }
		}
		if (live.status.now !== undefined) trail.tick(live.status.now);       // after the events: it is later than they are
		live.log = live.log.slice(-200);
		for (const id of went) editor.overlay.fly(id);
		if (trail.leaf !== before || last) this.running(trail.leaf, last);
		clearTimeout(live.later);
		if (performance.now() - (live.shown || 0) > 400) { live.shown = performance.now(); this.live_now(); } else live.later = setTimeout(() => { live.shown = performance.now(); this.live_now(); }, 400);
	}
}
