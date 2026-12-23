// The editor: one machine, two views of it, and the panel beside them.
import { DrawingView } from './modules/drawing_view.js';
import { call } from './modules/host.js';
import { entries } from './modules/linear_layout.js';
import { LinearView } from './modules/linear_view.js';
import { Model } from './modules/model.js';
import { Overlay } from './modules/overlay.js';
import { Panels, h } from './modules/panels.js';

const $ = (id) => document.getElementById(id), every = (query) => document.querySelectorAll(query);
const query = new URLSearchParams(location.search);
const phone = matchMedia('(max-width: 640px)'), narrow = matchMedia('(max-width: 1080px)');
const KEYS = [['Both views', [['Ctrl+S', 'save'], ['Ctrl+O', 'open'], ['Ctrl+Z, Ctrl+Y', 'undo, redo'], ['Delete, d', 'delete what is selected']]],
	['Drawing', [['s', 'a state where the mouse is'], ['i', 'an initial state'], ['t', 'a transition: click a border, then the other one'], ['Space', 'while drawing it: the other corner'],
		['Backspace', 'while drawing it: one corner back'], ['f', 'show all'], ['Ctrl+wheel', 'zoom'], ['Drag the paper', 'move it'], ['Shift+drag a state', 'without its substates'],
		['Ctrl+click', 'select several states'], ['Shift+click a transition', 'draw the rest of it anew'], ['Double click on it', 'another corner']]],
	['Linear', [['F2, Enter', 'write in the row'], ['s, Shift+S', 'a state after it, inside it'], ['t, e, c', 'a transition, an internal event, another branch'], ['Alt+↑ ↓', 'move the row'],
		['Tab, Shift+Tab', 'into the state before, out of its state'], ['Drag an arrow', 'to another state; to the empty place: internal'], ['Drag a state', 'into another one; with Alt: before it']]]];

class Editor {
	constructor(start) {
		Object.assign(this, { name: 'machine', path: '', jobs: [], selection: { type: null }, running: { active: [], transition: '' }, marks: new Map(), busy: Promise.resolve() });
		this.model = new Model(structuredClone(start.model));
		this.blank = start.model;
		this.drawing = new DrawingView(this);
		this.linear = new LinearView(this, $('linear'));
		this.overlay = new Overlay(this);
		this.panels = new Panels(this, start);
		this.saved = this.text();
		this.focus = 'drawing';
		this.wire();
	}

	text() { const { view, ...rest } = this.model.data; return JSON.stringify(rest) + this.name; }

	wire() {
		for (const b of every('[data-do]')) b.addEventListener('click', () => this.guard(() => this.do(b.dataset.do)));
		for (const b of every('.segments [data-view]')) b.addEventListener('click', () => this.view(b.dataset.view));
		for (const b of every('.bottom [data-pane]')) b.addEventListener('click', () => this.pane(b.dataset.pane));
		for (const b of every('[data-tab]')) b.addEventListener('click', () => this.guard(() => this.panels.show(b.dataset.tab)));
		for (const b of every('[data-tool]')) b.addEventListener('click', () => this.tool(b.getAttribute('aria-pressed') === 'true' ? '' : b.dataset.tool));
		for (const b of every('[data-zoom]')) b.addEventListener('click', () => this.drawing.zoom(+b.dataset.zoom));
		for (const b of every('[data-linear]')) b.addEventListener('click', () => this.guard(() => this.linear.run(b.dataset.linear)));
		$('file-name').addEventListener('click', () => this.guard(() => this.do('open')));
		$('drawing-pane').addEventListener('pointerdown', () => { this.focus = 'drawing'; });
		$('linear-pane').addEventListener('pointerdown', () => { this.focus = 'linear'; });
		document.addEventListener('keydown', (event) => this.key(event));
		window.addEventListener('beforeunload', (event) => { if (this.dirty) event.preventDefault(); });
		this.divider();
	}

	divider() {
		const bar = $('divider'), work = $('work');
		const put = (share) => { const p = Math.max(15, Math.min(85, share)); document.body.style.setProperty('--split', `${p}%`); localStorage.setItem('chsm.split', p); };
		put(+localStorage.getItem('chsm.split') || 55);
		bar.addEventListener('pointerdown', (e) => bar.setPointerCapture(e.pointerId));
		bar.addEventListener('pointermove', (e) => {
			if (!bar.hasPointerCapture(e.pointerId)) return;
			const box = work.getBoundingClientRect(), stacked = getComputedStyle(work).flexDirection === 'column';
			put(stacked ? ((e.clientY - box.top) / box.height) * 100 : ((e.clientX - box.left) / box.width) * 100);
		});
		bar.addEventListener('keydown', (e) => {
			const step = { ArrowLeft: -5, ArrowUp: -5, ArrowRight: 5, ArrowDown: 5 }[e.key];
			if (step) { e.stopPropagation(); put(parseFloat(document.body.style.getPropertyValue('--split')) + step); }
		});
	}

	// looks --------------------------------------------------------------------------------------------
	view(name) {
		document.body.dataset.view = name;
		localStorage.setItem('chsm.view', name);
		for (const b of every('.segments [data-view]')) b.setAttribute('aria-checked', b.dataset.view === name);
		if (name !== 'both') this.focus = name;
		this.linear.render();
	}

	/** On a phone: the one thing that is shown. */
	pane(name) {
		document.body.dataset.pane = name;
		for (const b of every('.bottom [data-pane]')) b.setAttribute('aria-current', b.dataset.pane === name);
		if (name === 'drawing' || name === 'linear') this.focus = name;
		else this.guard(() => this.panels.show(name));
		this.linear.render();
	}

	theme(name) {
		document.documentElement.dataset.theme = name;
		localStorage.setItem('chsm.theme', name);
	}

	tool(name) {
		for (const b of every('[data-tool]')) b.setAttribute('aria-pressed', b.dataset.tool === name);
		this.drawing.use(name);
	}

	say(text, error = false) {
		const toast = $('toast');
		toast.textContent = text;
		toast.className = `shown${error ? ' error' : ''}`;
		clearTimeout(this.quiet);
		this.quiet = setTimeout(() => { toast.className = ''; }, error ? 6000 : 3500);
	}

	/** Runs one thing after the other; what goes wrong is told. */
	guard(work) {
		const run = async () => { try { return await work(); } catch (error) { if (error.name !== 'HostError' && error.constructor.name !== 'HostError') console.error(error); this.say(error.message, true); return undefined; } };
		this.busy = this.busy.then(run);
		return this.busy;
	}

	// the machine ----------------------------------------------------------------------------------------
	load({ model, name, path, kind = '', jobs = [], warnings = [], new: fresh }, message = '') {
		this.model = new Model(model);
		Object.assign(this, { name, path, kind, jobs, fresh, selection: { type: null }, running: { active: [], transition: '' }, marks: new Map() });
		this.panels.halt();
		this.panels.folder = undefined;
		this.drawing.gui.set_view(this.model.get_view());
		this.drawing.redraw();
		this.saved = fresh ? '' : this.text();
		this.refresh();
		if (Object.keys(model.states).length > 1) requestAnimationFrame(() => this.drawing.fit());
		else this.drawing.gui.set_view({ translate: [80, 30], scale: 10 });
		if (warnings.length || message) this.say(warnings.length ? warnings.join('\n') : message, warnings.length > 0);
	}

	/** One of the edits of chsm/edit.py; the drawing follows. */
	async edit(command) {
		const { model, select } = await call('edit', { model: this.model.data, command });
		this.model.data = { ...model, view: this.model.data.view };
		this.drawing.redraw();
		if (select) this.selection = select in model.transitions ? { type: 'transition', id: select } : command.do === 'set_row' ? this.last_row(select, command.line) : { type: 'state', id: select };
		this.changed();
		this.linear.show(this.selection);
	}

	last_row(state, line) {
		const all = entries(this.model.data.states[state].text);
		return all.length ? { type: 'row', id: state, line: (all.find(([at]) => at === line) || all.at(-1))[0] } : { type: 'state', id: state };
	}

	rowText(state, line) { return (entries(this.model.data.states[state]?.text || []).find(([at]) => at === line) || [0, ''])[1]; }

	remove() {
		const { type, id, line } = this.selection;
		const command = { state: { do: 'delete_state', state: id }, transition: { do: 'delete_transition', transition: id }, row: { do: 'set_row', state: id, line, text: '' } }[type];
		return command && this.guard(() => this.edit(command));
	}

	changed() {
		this.model.save_state(this.drawing.gui.get_view());
		this.panels.halt();                                // the machine that ran is another one
		this.refresh();
	}

	refresh() {
		const { data } = this.model, { type, id } = this.selection;
		if ((type === 'state' && !data.states[id]) || (type === 'transition' && !data.transitions[id]) || (type === 'row' && !this.rowText(id, this.selection.line))) this.selection = { type: null };
		this.dirty = this.text() !== this.saved;
		$('dirty').hidden = !this.dirty;
		$('title').textContent = this.path ? this.path.split(/[/\\]/).pop() : this.name;
		document.title = `${this.dirty ? '• ' : ''}${this.name} – CHSM`;
		$('empty').hidden = Object.keys(data.states).length > 1;
		this.mark();
		this.panels.force = true;
		this.panels.edit();
		this.panels.force = false;
		clearTimeout(this.later);
		this.later = setTimeout(() => this.guard(async () => {
			await this.panels.check();
			if (this.panels.tab === 'code' || this.panels.tab === 'run') await this.panels.show();
		}), 250);
	}

	select(selection, show = false) {
		this.selection = selection || { type: null };
		this.mark();
		if (this.panels.tab === 'edit' || (selection && !phone.matches)) { if (this.panels.tab === 'check' || this.panels.tab === 'run') this.panels.edit(); else this.panels.show(this.panels.tab === 'edit' || this.panels.tab === undefined ? 'edit' : this.panels.tab); }
		if (show) {
			if (phone.matches) this.pane('linear');
			this.linear.show(this.selection);
		}
	}

	mark() {
		this.drawing.mark();
		this.linear.render();
	}

	step(way) {
		const view = this.drawing.gui.get_view(), before = this.model.data;
		this.model[way]();
		if (this.model.data === before) return;
		this.drawing.gui.set_view(view);
		this.drawing.redraw();
		this.refresh();
	}

	// commands ---------------------------------------------------------------------------------------------
	async do(name) {
		switch (name) {
			case 'undo': case 'redo': return this.step(name);
			case 'save': return this.save();
			case 'open': return this.files();
			case 'new': return this.leave(() => this.load({ model: structuredClone(this.blank), name: 'machine', path: '' }));
			case 'fit': return this.drawing.fit();
			case 'arrange': await this.edit({ do: 'arrange' }); return this.drawing.fit();
			// like the s key: the new state is named at once, in its row
			case 'first': await this.edit({ do: 'add_state' }); if (document.body.dataset.view === 'drawing') return undefined; this.focus = 'linear'; return this.linear.rename();
			case 'theme': return this.theme(document.documentElement.dataset.theme === 'dark' ? 'light' : 'dark');
			case 'panel': { const gone = document.body.classList.toggle('no-panel'); if (!narrow.matches) localStorage.setItem('chsm.panel', gone ? 'no' : 'yes'); return this.linear.render(); }
			case 'help': return this.help();
			default: return undefined;
		}
	}

	leave(go) {
		if (this.dirty && !confirm(`${this.name} has changes that are not saved. Leave them?`)) return undefined;
		return go();
	}

	async save() {
		if (!this.path) return this.files(true);
		this.model.set_view(this.drawing.gui.get_view());
		const { path, jobs = [] } = await call('save', { path: this.path, model: this.model.data, new: !!this.fresh });
		Object.assign(this, { path, jobs, fresh: false, saved: this.text() });
		this.refresh();
		return this.say(`Saved: ${path}`);
	}

	/** The files dialog: to open, or to choose where to save. */
	async files(save = false, at = this.path) {
		const dialog = $('files'), list = h('div.list');
		const name = h('input', { value: this.name, 'aria-label': 'Name of the file', spellcheck: 'false' });
		const done = (work) => this.guard(async () => { await work(); dialog.close(); });
		let here = '';
		const go = async (path) => {
			const found = await call('list', { path });
			here = found.path;
			const below = (f) => `${found.path}/${f}`;
			where.textContent = found.path;
			list.replaceChildren(...[found.up && h('button.folder', { onclick: () => this.guard(() => go(found.up)) }, '..'),
				...found.roots.filter((r) => !found.path.startsWith(r)).map((r) => h('button.folder', { onclick: () => this.guard(() => go(r)) }, r)),
				...found.folders.map((f) => h('button.folder', { onclick: () => this.guard(() => go(below(f))) }, f)),
				...found.files.map((f) => h('button', { onclick: () => (save ? Object.assign(name, { value: f.replace(/\.\w+$/, '') })
					: this.leave(() => done(async () => this.load(await call('open', { path: below(f) }))))) }, f)),
				!found.files.length && !save && h('p', {}, 'No drawings in this folder.')].filter(Boolean));
		};
		const keep = () => done(async () => {
			this.name = name.value.replace(/\.(html|qmodel)$/, '') || 'machine';
			this.path = `${here}/${this.name}.html`;
			this.fresh = true;
			try { await this.save(); } catch (error) { this.path = ''; throw error; }
		});
		const where = h('div.where');
		dialog.replaceChildren(h('h2', {}, save ? 'Save as' : 'Open'), where, list, save ? h('div.line', {}, name, h('button.primary', { onclick: keep }, 'Save'), h('button', { onclick: () => dialog.close() }, 'Cancel'))
			: h('div.line', {}, h('span.space'), h('button', { onclick: () => dialog.close() }, 'Cancel')));
		await go(at ? at.replace(/[/\\][^/\\]*$/, '') : '');
		dialog.showModal();
		if (save) name.select();
	}

	help() {
		const dialog = $('help');
		dialog.replaceChildren(h('h2', {}, 'Keys'), h('div.list', {}, KEYS.map(([title, keys]) => h('div', {}, h('h3', {}, title), h('table', {}, keys.map(([k, t]) => h('tr', {}, h('td', {}, k), h('td', {}, t))))))),
			h('div.line', {}, h('span.space'), h('button', { onclick: () => dialog.close() }, 'Close')));
		dialog.showModal();
	}

	key(event) {
		if (event.isComposing || document.querySelector('dialog[open]')) return;
		const command = (event.ctrlKey || event.metaKey) && { s: 'save', o: 'open', z: event.shiftKey ? 'redo' : 'undo', y: 'redo' }[event.key.toLowerCase()];
		const writing = event.target.closest?.('input, textarea, select');
		if (command && !(writing && (command === 'undo' || command === 'redo'))) {
			event.preventDefault();
			writing?.blur();                               // what was typed belongs to it
			this.guard(() => this.do(command));
			return;
		}
		if (writing || (event.target.closest?.('button, #panel') && ['Enter', ' ', 'Tab'].includes(event.key))) return;
		if (event.key === '?') { this.help(); return; }
		const linear = document.body.dataset.view === 'linear' || (document.body.dataset.view === 'both' && this.focus === 'linear');
		if ((linear ? this.linear : this.drawing).key(event)) event.preventDefault();
	}
}

const start = await call('start').catch((error) => { $('toast').textContent = error.message; $('toast').className = 'shown error'; throw error; });
const editor = window.editor = new Editor(start);
editor.theme(query.get('theme') || localStorage.getItem('chsm.theme') || (matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light'));
if (narrow.matches || localStorage.getItem('chsm.panel') === 'no') document.body.classList.add('no-panel');
editor.view(localStorage.getItem('chsm.view') || 'both');
editor.pane('drawing');
editor.panels.show('edit');
editor.drawing.gui.set_view({ translate: [80, 30], scale: 10 });
editor.refresh();
const first = query.get('open') || start.opened;
editor.guard(async () => {
	if (first) editor.load(await call('open', { path: first }));
	if (query.get('live')) await editor.panels.follow(query.get('live'), {}, query.get('machine') || '');
});
