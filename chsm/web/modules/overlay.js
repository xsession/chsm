// What a running machine adds to both views: the movement along a transition and the heat of states and transitions.
import { seconds } from './trail.js';

const NS = 'http://www.w3.org/2000/svg', calm = matchMedia('(prefers-reduced-motion: reduce)');
const make = (name, attributes, text) => {
	const e = document.createElementNS(NS, name);
	for (const [k, v] of Object.entries(attributes)) e.setAttribute(k, v);
	if (text) { const t = document.createElementNS(NS, 'title'); t.textContent = text; e.append(t); }
	return e;
};
const percent = (share) => (share >= 0.995 ? '100 %' : share >= 0.0995 ? `${Math.round(share * 100)} %` : share >= 0.001 ? `${(share * 100).toFixed(1)} %` : '<0.1 %');
const times = (n) => (n >= 1e6 ? `${(n / 1e6).toFixed(1)}M` : n >= 1e4 ? `${(n / 1e3).toFixed(0)}k` : `${Math.round(n)}`);

export class Overlay {
	constructor(editor) {
		this.editor = editor;
		this.mode = localStorage.getItem('chsm.heat') || 'recent';
		this.window = +localStorage.getItem('chsm.window') || 30;
		this.trail = null;
		this.flying = 0;
		const { drawing } = editor.drawing.gui, $ = (id) => document.getElementById(id);
		Object.assign(this, { drawing, under: make('g', { class: 'heat-under' }), over: make('g', { class: 'heat-over' }), bar: $('heat') });
		for (const b of this.bar.querySelectorAll('[data-heat]')) b.addEventListener('click', () => { this.mode = b.dataset.heat; localStorage.setItem('chsm.heat', this.mode); this.paint(); });
		this.bar.querySelector('select').addEventListener('change', (e) => { this.window = +e.target.value; localStorage.setItem('chsm.window', this.window); this.paint(); });
		this.bar.querySelector('select').value = String(this.window);
		this.bar.querySelector('[data-clear]').addEventListener('click', () => { this.trail?.clear(); this.paint(); });
	}

	/** Shows this trail from now on; null: nothing. */
	follow(trail) {
		this.trail = trail;
		clearInterval(this.timer);
		if (trail) this.timer = setInterval(() => this.paint(), 400);
		this.paint();
	}

	/** What tests went through (sequences.run_all); null: nothing. */
	cover(result) {
		this.covered = result && { states: new Set(result.states.missing), transitions: new Set(result.transitions.missing) };
		this.paint();
	}

	get heat() { return this.trail && this.mode !== 'off' ? this.trail.heat(this.mode === 'recent' ? this.window : Infinity) : null; }

	paint() {
		const { editor, trail, bar } = this, heat = this.heat, { data } = editor.model;
		bar.hidden = !trail;
		for (const b of bar.querySelectorAll('[data-heat]')) b.setAttribute('aria-checked', b.dataset.heat === this.mode);
		bar.querySelector('select').hidden = this.mode !== 'recent';
		bar.querySelector('.scale').hidden = !heat;
		const ids = heat && new Map(Object.entries(data.states).filter(([, s]) => s.type === 'normal').map(([id, s]) => [s.title, id]));
		const covered = !trail && this.covered;
		const of_state = new Map(), most = { share: 0, count: 0 };
		for (const [name, s] of heat?.states || []) if (ids.has(name)) { of_state.set(ids.get(name), { ...s }); most.share = Math.max(most.share, s.share); }
		for (const n of heat?.transitions.values() || []) most.count = Math.max(most.count, n);
		if (heat) bar.querySelector('.most').textContent = most.share ? percent(most.share) : '';
		this.on_drawing(of_state, heat, most);
		this.on_outline(of_state, heat, most);
		const { gui } = editor.drawing, { linear } = editor, tested = (missing) => (missing ? 'untested' : 'tested');
		for (const [id, part] of Object.entries(gui.states)) {
			part.obj.classList.toggle('tested', !!covered && data.states[id]?.type === 'normal' && !covered.states.has(id));
			part.obj.classList.toggle('untested', !!covered && covered.states.has(id));
		}
		if (!covered) return;
		const counted = (id) => data.states[data.connectors[data.transitions[id]?.start]?.parent]?.type === 'normal';
		for (const [id, part] of Object.entries(gui.paths)) if (counted(id)) this.under.append(make('path', { d: part.line.getAttribute('d'), class: `cover ${tested(covered.transitions.has(id))}` }));
		if (!linear.plan || !linear.under) return;
		for (const row of linear.plan.rows.filter((r) => r.kind === 'state')) linear.under.append(make('rect', { class: `cover-row ${tested(covered.states.has(row.state))}`, x: row.x, y: row.y - 11, width: +linear.svg.getAttribute('width') - row.x, height: 20 }));
		for (const link of linear.plan.links) for (const row of link.rows) if (counted(row.transition)) linear.under.append(make('path', { class: `cover ${tested(covered.transitions.has(row.transition))}`, d: `M${row.end + 6} ${row.y}H${link.x}V${link.rail}` }));
	}

	on_drawing(of_state, heat, most) {
		const { gui } = this.editor.drawing;
		if (this.drawing.firstChild !== this.under) this.drawing.prepend(this.under);
		this.drawing.append(this.over);
		this.under.replaceChildren();
		for (const old of [...this.over.querySelectorAll('.share')]) old.remove();
		for (const [id, part] of Object.entries(gui.states)) {
			const s = of_state.get(id);
			part.obj.classList.toggle('heated', !!s);
			if (!s) continue;
			part.obj.style.setProperty('--h', `${strength(s.share, most.share)}%`);
			const { pos: [x, y], size: [w] } = this.editor.model.data.states[id], t = make('text', { x: x + w - 0.5, y: y - 0.35, class: 'share' });
			t.textContent = percent(s.share);
			this.over.append(t);
		}
		for (const [id, n] of heat?.transitions || []) {
			const d = gui.paths[id]?.line.getAttribute('d');
			if (d) this.under.append(make('path', { d, class: 'heat-wire', style: `--h: ${strength(n, most.count)}%; stroke-width: ${0.35 + 1.1 * Math.sqrt(n / most.count)}` }));
		}
		for (const [id, part] of Object.entries(gui.paths)) part.tell(heat?.transitions.has(id) ? `${times(heat.transitions.get(id))} times in ${seconds(heat.span)}` : '');
	}

	on_outline(of_state, heat, most) {
		const { linear } = this.editor, { plan } = linear;
		if (!plan || !linear.under) return;
		linear.under.replaceChildren();
		linear.over.replaceChildren();
		if (!heat) return;
		const { states } = this.editor.model.data, width = +linear.svg.getAttribute('width');
		for (const row of plan.rows.filter((r) => r.kind === 'state')) {
			const inside = [...of_state].filter(([id]) => { for (let at = id; at; at = states[at]?.parent) if (at === row.state) return true; return false; });
			if (!inside.length || (!of_state.has(row.state) && !row.hidden)) continue;      // only the innermost of what is shown
			const share = inside.reduce((sum, [, s]) => sum + s.share, 0);
			linear.under.append(make('rect', { class: 'heat-row', x: row.x, y: row.y - 11, width: width - row.x, height: 20, style: `--h: ${strength(share, most.share)}%` }));
			const t = make('text', { class: 'share', x: row.end + 10, y: row.y + 4 });
			t.textContent = percent(share);
			linear.over.append(t);
		}
		for (const link of plan.links) for (const row of link.rows) {
			const n = heat.transitions.get(row.transition);
			if (!n) continue;
			linear.under.append(make('path', { class: 'heat-wire', d: `M${row.end + 6} ${row.y}H${link.x}V${link.rail}`, style: `--h: ${strength(n, most.count)}%; stroke-width: ${3 + 8 * Math.sqrt(n / most.count)}` }));
			const t = make('text', { class: 'share', x: row.end + 12, y: row.y - 3 });
			t.textContent = `×${times(n)}`;
			linear.over.append(t);
		}
	}

	/** A dot goes along the transition in both views. */
	fly(id) {
		if (calm.matches || document.hidden || this.flying > 24) return;
		const line = this.editor.drawing.gui.paths[id]?.line.getAttribute('d');
		if (line) this.dot(this.over, line, 0.65);
		const { plan } = this.editor.linear;
		for (const link of plan?.links || []) for (const row of link.rows) if (row.transition === id) this.dot(this.editor.linear.fx, `M${row.end + 6} ${row.y}H${link.x}V${link.rail}`, 5);
	}

	dot(layer, d, r) {
		if (!layer) return;
		const path = make('path', { d, class: 'moving', pathLength: 1 }), dot = make('circle', { r, class: 'mover' }), begin = performance.now();
		const length = path.getTotalLength();
		layer.append(path, dot);
		this.flying += 1;
		const step = (now) => {
			const t = Math.min(1, (now - begin) / 450), at = path.getPointAtLength(length * t * (2 - t));
			dot.setAttribute('cx', at.x);
			dot.setAttribute('cy', at.y);
			path.style.opacity = Math.min(1, 2 - 1.6 * ((now - begin) / 450));
			if (now - begin < 560 && dot.isConnected) { requestAnimationFrame(step); return; }
			path.remove();
			dot.remove();
			this.flying -= 1;
		};
		requestAnimationFrame(step);
	}
}

/** 8 … 100: the least that is there can be seen; small shares stay apart (square root). */
const strength = (value, most) => (most > 0 ? Math.round(8 + 92 * Math.sqrt(Math.min(1, value / most))) : 0);
export { percent, times };
