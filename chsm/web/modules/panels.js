// The tabs of the panel: Edit, Check, Simulate, Code, Debug.
import { HostError, call, listen, silence } from './host.js';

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
		this.target = localStorage.getItem('chsm.target') || 'c';
		this.run = null;
		this.debug = { status: {}, vars: {}, log: [], port: start.debug_port };
		this.answers = {};
		this.open = new Set();
	}

	show(tab = this.tab || 'edit') {
		this.tab = tab;
		for (const b of document.querySelectorAll('[data-tab]')) b.setAttribute('aria-selected', b.dataset.tab === tab);
		for (const b of document.querySelectorAll('.body')) b.classList.toggle('shown', b.id === `tab-${tab}`);
		return this[{ debug: 'debugging', run: 'run_tab' }[tab] || tab]();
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
		this.run = await call('simulate', { model: this.editor.model.data, answers: this.answers });
		this.ran();
	}

	async send(signal) {
		if (!this.run) await this.begin();
		this.run = await call('send', { id: this.run.id, signal, answers: this.answers });
		this.ran();
	}

	stop() {
		this.run = null;
		this.ran();
	}

	ran() {
		this.editor.running = { active: this.run?.active || [], transition: this.run?.transition || '' };
		this.editor.mark();
		this.show('run');
	}

	run_tab() {
		const { run, editor } = this, go = (f) => () => editor.guard(f), box = $('tab-run');
		if (!run) {
			box.replaceChildren(h('p', {}, 'Runs the machine in the same order as the generated code. Functions with C in the drawing run it; the others are only listed.'),
				h('div.line', {}, h('button.primary', { onclick: go(() => this.begin()) }, 'Start')));
			return;
		}
		const titles = [...run.active].reverse().map((id) => editor.model.data.states[id]?.title || id);
		const log = h('ol.log', {}, run.log.map((e) => h(`li.${e.kind}${e.answer === false ? '.no' : ''}`, {}, {
			signal: () => `▸ ${e.name}`, state: () => `→ ${e.name}`, call: () => `${e.name}(${e.parameters})`, guard: () => `${e.name}(${e.parameters}) ${e.answer ? 'yes' : 'no'}`,
		}[e.kind]())));
		const variables = Object.entries(run.variables);
		box.replaceChildren(...[h('div.line', {}, h('button', { onclick: go(() => this.begin()) }, 'Start again'), h('button', { onclick: () => this.stop() }, 'Stop')),
			h('div.path', {}, titles.map((t) => h('span', {}, t))),
			h('h3', {}, 'Send an event'), h('div.signals', {}, run.signals.map((s) => h(`button${run.enabled.includes(s) ? '' : '.off'}`,
				{ onclick: go(() => this.send(s)), title: run.enabled.includes(s) ? '' : 'not handled in this state' }, s))),
			run.guards.length && h('h3', {}, 'Guards answer'), ...run.guards.map((g) => h('label.switch', {}, h('input', { type: 'checkbox', checked: !!this.answers[g],
				onchange: (e) => { this.answers[g] = e.target.checked; } }), g)),
			variables.length && h('h3', {}, 'Variables'), variables.length && h('table', {}, variables.map(([k, v]) => h('tr', {}, h('td', {}, k), h('td', {}, String(v))))),
			h('h3', {}, 'What happened'), log].filter(Boolean));
		log.scrollTop = log.scrollHeight;
	}

	// code -----------------------------------------------------------------------------------------------
	async code() {
		const { editor, start } = this, box = $('tab-code');
		const choice = h('select', { 'aria-label': 'Language', onchange: () => { this.target = choice.value; localStorage.setItem('chsm.target', this.target); this.file = ''; editor.guard(() => this.code()); } },
			Object.entries({ ...start.targets, qmodel: 'QModel (QP, QM)' }).map(([k, t]) => h('option', { value: k, selected: k === this.target }, t)));
		choice.value = this.target;
		const turn = this.turn = (this.turn || 0) + 1;
		let files = {}, problem = '';
		try {
			({ files } = await call('generate', { model: editor.model.data, name: editor.name, target: this.target }));
		} catch (error) {
			if (!(error instanceof HostError)) throw error;
			problem = error.message;
		}
		if (turn !== this.turn) return;                    // a newer one is on its way
		const names = Object.keys(files), name = names.includes(this.file) ? this.file : names[0];
		const where = h('input', { value: this.folder ?? (editor.path ? editor.path.replace(/[^/\\]*$/, '') : ''), 'aria-label': 'Folder', placeholder: 'folder' });
		const write = async () => {
			this.folder = where.value;
			const { written } = await call('write', { model: editor.model.data, name: editor.name, target: this.target, folder: where.value });
			editor.say(`Written:\n${written.join('\n')}`);
		};
		const jobs = async () => { await editor.save(); editor.say(`Written:\n${(await call('run', { model: editor.model.data, path: editor.path })).written.join('\n')}`); };
		const old = box.querySelector('.code')?.scrollTop;
		box.replaceChildren(...[h('div.line', {}, choice), editor.jobs.length && h('div.line', {}, h('button.primary', { onclick: () => editor.guard(jobs) }, `Run the jobs of the project (${editor.jobs.length})`)),
			problem ? h('p', {}, problem) : h('div.chips', {}, names.map((n) => h('button', { 'aria-pressed': n === name, onclick: () => { this.file = n; this.code(); } }, n))),
			!problem && h('pre.code', { tabindex: 0 }, files[name]),
			!problem && h('div.line', {}, where, h('button', { onclick: () => editor.guard(write) }, 'Write the files'),
				h('button', { onclick: () => navigator.clipboard?.writeText(files[name]).then(() => editor.say('Copied')) }, 'Copy'))].filter(Boolean));
		if (old) box.querySelector('.code')?.scrollTo(0, old);
	}

	// debug ----------------------------------------------------------------------------------------------
	debugging() {
		const { debug, editor } = this, { status } = debug;
		const port = h('input', { type: 'number', value: debug.port, 'aria-label': 'Port', onchange: () => { debug.port = +port.value; } });
		const begin = async () => { listen((m) => this.heard(m)); debug.status = { listening: true, port: (await call('debug_start', { port: +port.value })).port }; this.debugging(); };
		const end = async () => { await call('debug_stop'); silence(); Object.assign(debug, { status: {}, vars: {}, log: [] }); editor.running = { active: [], transition: '' }; editor.mark(); this.debugging(); };
		$('tab-debug').replaceChildren(...[h('p', {}, 'A running program connects to this port and reports its states, one JSON object per line.'),
			h('div.line', {}, port, h('button.primary', { onclick: () => editor.guard(status.listening ? end : begin) }, status.listening ? 'Stop' : 'Listen')),
			status.listening && h('p', {}, status.connected ? 'A machine is connected.' : `Waits on port ${status.port}.`),
			Object.keys(debug.vars).length && h('table', {}, Object.entries(debug.vars).map(([k, v]) => h('tr', {}, h('td', {}, k), h('td', {}, JSON.stringify(v))))),
			debug.log.length && h('ol.log', {}, debug.log.map((t) => h('li', {}, t)))].filter(Boolean));
	}

	heard({ event, data }) {
		const { debug, editor } = this;
		if (event === 'DEBUG_STATUS') debug.status = data;
		else if (data.type === 'state') {
			const ids = Object.entries(editor.model.data.states).filter(([, s]) => (data.active || []).includes(s.title)).map(([id]) => id);
			editor.running = { active: ids, transition: '' };
			editor.mark();
		} else if (data.type === 'variables') debug.vars = data.vars || {};
		else if (data.type === 'event') debug.log = [...debug.log, `${data.name} ${data.data ?? ''}`].slice(-200);
		else if (data.type === 'reset') { editor.running = { active: [], transition: '' }; editor.mark(); }
		if (this.tab === 'debug') this.debugging();
	}
}
