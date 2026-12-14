// The linear view: shows the machine as an outline and edits it. Edits go to chsm/edit.py through `editor.edit()`.
import { ROW, layout } from './linear_layout.js';

const NS = 'http://www.w3.org/2000/svg';
const el = (name, attributes = {}, parent = null, text = null) => {
	const e = document.createElementNS(NS, name);
	for (const [k, v] of Object.entries(attributes)) e.setAttribute(k, v);
	if (text !== null) e.textContent = text;
	parent?.append(e);
	return e;
};

export class LinearView {
	constructor(editor, host) {
		this.editor = editor;
		this.host = host;                                  // the element it scrolls in
		this.svg = el('svg', { class: 'linear', role: 'tree', 'aria-label': 'State machine as an outline' }, host);
		this.fx = el('g');                                 // what moves; it stays while the rest is drawn anew
		this.folded = new Set();
		this.drag = null;
		const context = document.createElement('canvas').getContext('2d'), known = new Map();
		this.measure = (text, bold) => {
			const key = `${bold}${text}`;
			if (!known.has(key)) {
				context.font = `${bold ? '600' : '400'} 13px ${getComputedStyle(host).fontFamily}`;
				known.set(key, context.measureText(text).width);
			}
			return known.get(key);
		};
		host.addEventListener('pointerdown', (e) => this.down(e));
		host.addEventListener('pointermove', (e) => this.moved(e));
		host.addEventListener('pointerup', (e) => this.up(e));
		host.addEventListener('pointercancel', () => this.drop());
		host.addEventListener('dblclick', (e) => { const row = this.rowOf(e); if (row && !e.target.closest('.fold')) this.rename(row); });
		new ResizeObserver(() => this.render()).observe(host);
	}

	// looks --------------------------------------------------------------------------------------------
	render() {
		if (this.input || this.drag || !this.host.clientWidth) return;
		const model = this.editor.model.data;
		const plan = this.plan = layout(model, this.folded, this.measure, this.host.clientWidth < 520 ? 34 : 90);
		const width = Math.max(plan.width, this.host.clientWidth - 2), height = Math.max(plan.height + ROW, 60);
		this.svg.replaceChildren();
		this.svg.setAttribute('width', width);
		this.svg.setAttribute('height', height);
		const back = el('g', {}, this.svg);
		this.under = el('g', { class: 'heat-under' }, this.svg);
		const wires = el('g', {}, this.svg), front = el('g', {}, this.svg);
		this.over = el('g', { class: 'heat-over' }, this.svg);
		this.svg.append(this.fx);
		const { active, transition: taken } = this.editor.running, chosen = this.editor.selection, ways = this.editor.panels?.ways || {};
		const errors = this.editor.marks;
		for (const row of plan.rows) {
			const mine = this.isChosen(row, chosen), here = row.kind === 'state' && active.includes(row.state);
			const g = el('g', { class: `row ${row.kind}${mine ? ' chosen' : ''}${here ? ' active' : ''}${row.transition in ways ? ' ready' : ''}`, 'data-row': row.index, role: 'treeitem', 'aria-level': row.depth + 1 }, front);
			el('rect', { class: 'hit', x: 0, y: row.y - ROW / 2, width, height: ROW }, g);
			if (row.kind === 'state') {
				const y = plan.rail(row);
				el('line', { class: 'rail', x1: row.x, y1: y, x2: width, y2: y }, back);
				if (here) g.querySelector('.hit').classList.add('here'), el('line', { class: 'rail here', x1: row.x, y1: y, x2: width, y2: y }, back);
				if (row.last > row.index) el('line', { class: 'spine', x1: row.x, y1: y, x2: row.x, y2: plan.rows[row.last].y + ROW / 2 - 4 }, back);
				if (row.foldable) el('path', { class: 'fold', d: this.folded.has(row.state) ? `M${row.x + 4} ${row.y - 6}l6 5l-6 5z` : `M${row.x + 2} ${row.y - 4}h10l-5 6z` }, g);
			}
			if (row.kind === 'initial') el('circle', { class: 'start', cx: row.x, cy: row.y, r: 4 }, g);
			if (row.kind === 'choice') el('path', { class: 'diamond', d: `M${row.x} ${row.y - 5}l5 5l-5 5l-5 -5z` }, g);
			if (row.head) el('line', { class: 'twig', x1: row.x + 26, y1: row.y + 8, x2: row.x + 26, y2: row.y + row.count * ROW }, back);
			const text = el('text', { x: row.textX, y: row.y + 4 }, g);
			if (row.strong) el('tspan', { class: 'strong' }, text, row.strong);
			if (row.shown) el('tspan', { x: row.textX + row.strongWidth }, text, row.shown);
			if (row.hidden) el('tspan', { class: 'more', dx: 8 }, text, `… ${row.hidden}`);
			if (row.shown !== row.text) el('title', {}, g, row.text);
			if (row.internal && !row.head) {
				el('path', { class: 'tick', d: `M${row.end + 6} ${row.y}h18` }, g);
				el('rect', { class: 'handle stop', x: row.end + 24, y: row.y - 4, width: 8, height: 8, 'data-drag': row.index }, g);
			}
			if (errors.get(row.transition || row.state) && (row.transition || row.kind === 'state')) el('circle', { class: `flaw ${errors.get(row.transition || row.state)}`, cx: row.end + 10, cy: row.y - 7, r: 3 }, g);
		}
		for (const link of plan.links) {
			const ours = link.rows.filter((r) => r.transition && (r.transition === taken || this.isChosen(r, chosen)));
			const g = el('g', { class: 'net' }, wires);
			const line = `M${link.x} ${link.from}V${link.to}` + link.rows.map((r) => `M${r.end + 6} ${r.y}H${link.x}`).join('');
			el('path', { class: 'halo', d: line }, g);
			el('path', { class: 'wire', d: line }, g);
			for (const r of ours) el('path', { class: `wire ${r.transition === taken ? 'taken' : 'chosen'}`, d: `M${r.end + 6} ${r.y}H${link.x}V${link.rail}` }, g);
			const above = link.rows.some((r) => r.y < link.rail), below = link.rows.some((r) => r.y > link.rail);
			if (above) el('path', { class: 'arrow', d: `M${link.x} ${link.rail}l-3.5 -8h7z` }, g);
			if (below) el('path', { class: 'arrow', d: `M${link.x} ${link.rail}l-3.5 8h7z` }, g);
			const turns = link.rows.filter((r) => r.y !== link.from && r.y !== link.to);
			for (const r of turns) el('circle', { class: 'joint', cx: link.x, cy: r.y, r: 3 }, g);
			for (const r of link.rows) el('rect', { class: 'handle', x: r.end + 4, y: r.y - 10, width: Math.max(20, link.x - r.end), height: 20, 'data-drag': r.index }, front);
		}
		this.editor.overlay?.paint();
	}

	isChosen(row, { type, id, line }) {
		if (type === 'state') return row.kind === 'state' && row.state === id;
		if (type === 'transition') return row.transition === id;
		return type === 'row' && row.state === id && row.line === line && row.kind !== 'state';
	}

	show(selection) {
		const row = this.plan?.rows.find((r) => this.isChosen(r, selection));
		if (!row) return;
		const top = row.y - ROW / 2;
		if (top < this.host.scrollTop || top + ROW > this.host.scrollTop + this.host.clientHeight) this.host.scrollTop = top - this.host.clientHeight / 2;
	}

	get chosen() { return this.plan?.rows.find((r) => this.isChosen(r, this.editor.selection)); }

	// pointer ------------------------------------------------------------------------------------------
	rowOf(event) {
		const y = event.clientY - this.svg.getBoundingClientRect().top;
		return this.plan?.rows.find((r) => Math.abs(y - r.y) <= ROW / 2);
	}

	down(event) {
		if (this.input || event.button) return;
		const row = this.rowOf(event), drag = event.target.dataset?.drag;
		if (!row) return this.editor.select(null);
		if (event.target.closest('.fold')) {
			if (!this.folded.delete(row.state)) this.folded.add(row.state);
			return this.render();
		}
		const from = drag !== undefined ? this.plan.rows[+drag] : row;
		if (event.pointerType !== 'touch') event.preventDefault();
		this.host.focus({ preventScroll: true });
		this.begin = { row: from, link: drag !== undefined, x: event.clientX, y: event.clientY, id: event.pointerId };
	}

	moved(event) {
		if (!this.begin || (event.pointerType === 'touch' && !this.begin.link)) return;
		const { row, link, x, y } = this.begin;
		if (!this.drag) {
			if (Math.hypot(event.clientX - x, event.clientY - y) < 5 || (!link && row.kind !== 'state')) return;
			this.drag = el('g', { class: 'dragging' }, this.svg);
			this.host.setPointerCapture(event.pointerId);
		}
		const box = this.svg.getBoundingClientRect(), px = event.clientX - box.left, py = event.clientY - box.top, over = this.rowOf(event);
		const goal = over && this.plan.rows.find((r) => r.kind === 'state' && r.state === over.state);
		this.drag.replaceChildren();
		if (goal) el('rect', { class: 'goal', x: goal.x - 4, y: goal.y - ROW / 2, width: box.width - goal.x, height: ROW }, this.drag);
		if (link) el('path', { class: 'wire', d: `M${row.end + 6} ${row.y}H${px}V${py}` }, this.drag), el('circle', { class: 'joint', cx: px, cy: py, r: 4 }, this.drag);
		else el('text', { x: px + 12, y: py + 4 }, this.drag, row.strong);
		this.goal = goal;
		this.outside = !over || px > box.width - 4;
	}

	up(event) {
		const { begin, drag, goal } = this;
		this.drop();
		if (!begin) return;
		const { row, link } = begin;
		if (!drag) {
			if (row.kind !== 'state' && row.kind !== 'initial' && this.editor.panels.clicked({ transition: row.transition, signal: row.kind === 'trigger' ? row.strong : row.signal, state: row.state })) return;
			this.editor.select(row.kind === 'state' ? { type: 'state', id: row.state } : row.transition ? { type: 'transition', id: row.transition }
				: row.line !== undefined ? { type: 'row', id: row.state, line: row.line } : { type: 'state', id: row.state });
		} else if (link && goal) {
			this.editor.edit(row.transition ? { do: 'retarget', transition: row.transition, end: goal.state } : { do: 'to_external', state: row.state, line: row.line, end: goal.state });
		} else if (link && row.transition) {
			this.editor.edit({ do: 'to_internal', transition: row.transition });
		} else if (!link && goal && goal.state !== row.state) {
			this.editor.edit(event.altKey ? { do: 'set_parent', state: row.state, parent: this.editor.model.data.states[goal.state].parent, before: goal.state }
				: { do: 'set_parent', state: row.state, parent: goal.state });
		} else if (!link && !goal) this.editor.edit({ do: 'set_parent', state: row.state, parent: '__top__' });
	}

	drop() {
		this.drag?.remove();
		this.drag = this.begin = this.goal = null;
	}

	// editing in place ------------------------------------------------------------------------------------
	rename(row = this.chosen) {
		if (!row || this.input || row.head) return;
		const { data } = this.editor.model, state = data.states[row.state];
		const text = row.kind === 'state' ? state.title : row.transition ? data.transitions[row.transition].label
			: state.text.join('\n').split('\n').length && this.editor.rowText(row.state, row.line);
		const input = this.input = document.createElement('input');
		Object.assign(input, { className: 'inline', value: text.replace(/\s*\n\s*/g, ' '), spellcheck: false });
		input.style.left = `${row.textX - 5}px`;
		input.style.top = `${row.y - ROW / 2}px`;
		input.style.width = `${Math.max(160, Math.min(this.host.clientWidth - row.textX - 10, this.measure(text, true) + 60))}px`;
		this.host.append(input);
		input.select();
		input.focus();
		const done = (keep) => {
			if (!this.input) return;
			const value = input.value.trim();
			this.input = null;
			input.remove();
			if (keep && value !== text.trim()) {
				this.editor.edit(row.kind === 'state' ? { do: 'rename', state: row.state, title: value } : row.transition ? { do: 'set_label', transition: row.transition, label: value }
					: { do: 'set_row', state: row.state, line: row.line, text: value });
			}
			this.host.focus({ preventScroll: true });
			this.render();
		};
		input.addEventListener('keydown', (e) => { e.stopPropagation(); if (e.key === 'Enter') done(true); if (e.key === 'Escape') done(false); });
		input.addEventListener('blur', () => done(true));
	}

	/** The commands of the toolbar and the keys; they work on what is selected. */
	async run(command) {
		const row = this.chosen, state = row?.state, { editor } = this;
		const on = (edit) => state && editor.edit(edit);
		const place = () => (row.transition ? { transition: row.transition } : row.kind === 'state' ? { state } : { state, line: row.line });
		switch (command) {
			case 'state':
				await editor.edit({ do: 'add_state', parent: state ? editor.model.data.states[state].parent : '__top__', after: state || '' });
				return this.rename();
			case 'substate': await on({ do: 'add_state', parent: state }); return state && this.rename();
			case 'transition':
				await on({ do: 'add_transition', start: state, end: state, label: 'EVENT' });
				return state && this.rename();
			case 'internal':
				if (!state) return undefined;
				await editor.edit({ do: 'set_row', state, line: 1e6, text: 'EVENT/ action()' });
				return this.rename();
			case 'choice': {                                  // another branch for the same signal
				if (!row || row.kind === 'state' || row.kind === 'action' || row.kind === 'initial') return undefined;
				const signal = row.kind === 'choice' ? row.signal : row.strong;
				await editor.edit({ do: 'add_transition', start: state, end: row.target || state, label: `${signal} [condition()]` });
				return this.rename();
			}
			case 'rename': return this.rename();
			case 'up': return row && editor.edit({ do: 'move', ...place(), by: -1 });
			case 'down': return row && editor.edit({ do: 'move', ...place(), by: 1 });
			case 'in': return on({ do: 'indent', state });
			case 'out': return on({ do: 'outdent', state });
			case 'first': return on({ do: 'set_initial', state });
			case 'delete': return editor.remove();
			default: return undefined;
		}
	}

	key(event) {
		if (this.input || !this.plan) return false;
		const rows = this.plan.rows.filter((r) => !r.head), at = rows.indexOf(this.chosen);
		const go = (i) => { const row = rows[Math.max(0, Math.min(rows.length - 1, i))]; if (row) { this.editor.select(row.kind === 'state' ? { type: 'state', id: row.state } : row.transition ? { type: 'transition', id: row.transition } : { type: 'row', id: row.state, line: row.line }); this.show(this.editor.selection); } };
		const row = this.chosen, command = event.altKey ? { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'out', ArrowRight: 'in' }[event.key]
			: event.ctrlKey || event.metaKey ? null : { F2: 'rename', Enter: 'rename', s: 'state', S: 'substate', t: 'transition', e: 'internal', c: 'choice', i: 'first', Delete: 'delete', d: 'delete' }[event.key];
		if (command) this.run(command);
		else if (event.key === 'Tab' && row?.kind === 'state') this.run(event.shiftKey ? 'out' : 'in');
		else if (event.key === 'ArrowDown') go(at + 1);
		else if (event.key === 'ArrowUp') go(at < 0 ? 0 : at - 1);
		else if (event.key === 'ArrowLeft' && row?.foldable && !this.folded.has(row.state)) { this.folded.add(row.state); this.render(); }
		else if (event.key === 'ArrowRight' && row && this.folded.delete(row.state)) this.render();
		else return false;
		return true;
	}
}
