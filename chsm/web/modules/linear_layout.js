// The linear statechart notation (https://www.state-machine.com/linear-statechart-notation/): a state machine as an
// outline, with its transitions as links in lanes at the right. Only geometry in here, no DOM.
export const ROW = 24, INDENT = 26, MARGIN = 16, LANE = 14, LEAD = 24;

/** The parts of a label `SIGNAL [guard(x)]/ action`. */
export function parts(label) {
	const text = label.trim(), signal = (/^[A-Za-z_]\w*/.exec(text) || [''])[0];
	let rest = text.slice(signal.length).trim(), guard = '';
	if (rest[0] === '[') {
		let depth = 0, at = 0;
		for (; at < rest.length; at++) {
			if (rest[at] === '[') depth++;
			if (rest[at] === ']' && --depth === 0) break;
		}
		guard = rest.slice(1, at).trim();
		rest = rest.slice(at + 1).trim();
	}
	const action = rest.replace(/^\//, '').trim().replace(/^\{\s*([\s\S]*?)\s*\}$/, '$1').replace(/\s+/g, ' ');
	return { signal, guard, action };
}

/** The entries of a state's text: [first line, text]; one goes on until its } . */
export function entries(text) {
	const out = [];
	for (let at = 0; at < text.length;) {
		let end = at + 1;
		const open = () => { const t = text.slice(at, end).join('\n'); return t.split('{').length > t.split('}').length; };
		while (end < text.length && open()) end++;
		if (text.slice(at, end).join('').trim()) out.push([at, text.slice(at, end).join('\n')]);
		at = end;
	}
	return out;
}

/** The rows from top to bottom. A row: {kind, state, depth, strong, text, ...}; kinds: state, action, trigger, choice, initial. */
export function outline(model, folded = new Set()) {
	const { states, connectors, transitions } = model, rows = [];
	const out = (id) => states[id].connectors.filter((c) => connectors[c]?.dir === 'out').map((c) => connectors[c].transition).filter((t) => transitions[t]);
	const target = (t) => connectors[transitions[t].end]?.parent;

	const visit = (parent, depth) => {
		for (const id of states[parent].children) {
			const state = states[id];
			if (!state || state.type !== 'normal') continue;
			const row = { kind: 'state', state: id, depth, strong: state.title, text: '', hidden: 0 };
			rows.push(row);
			const start = rows.length;
			inside(id, depth + 1);
			row.foldable = rows.length > start;
			if (folded.has(id)) row.hidden = rows.splice(start).length;
			row.last = rows.length - 1;
		}
	};
	const initial = (id, depth) => {
		for (const child of states[id].children) {
			if (states[child]?.type !== 'initial') continue;
			for (const t of out(child)) {
				const { action } = parts(transitions[t].label);
				rows.push({ kind: 'initial', state: id, depth, strong: '', text: action ? `/ ${action}` : '', transition: t, target: target(t) });
			}
		}
	};
	const inside = (id, depth) => {
		const groups = new Map();
		const add = (entry) => { const list = groups.get(entry.signal); if (list) list.push(entry); else groups.set(entry.signal, [entry]); };
		for (const [line, text] of entries(states[id].text)) {
			const p = parts(text);
			if (['entry', 'exit', 'init'].includes(p.signal)) {
				if (p.action) rows.push({ kind: 'action', state: id, depth, strong: p.signal, text: `/ ${p.action}`, line });
			} else add({ ...p, line });
		}
		for (const t of out(id)) add({ ...parts(transitions[t].label), transition: t, target: target(t) });
		initial(id, depth);
		for (const [signal, list] of groups) {
			const show = ({ guard, action }, other) => [guard ? `[${guard}]` : other, action && `/ ${action}`].filter(Boolean).join(' ');
			const ref = (e) => ({ state: id, line: e.line, transition: e.transition, target: e.target, internal: e.transition === undefined });
			if (list.length === 1) {
				rows.push({ kind: 'trigger', depth, strong: signal, text: show(list[0], ''), ...ref(list[0]) });
				continue;
			}
			rows.push({ kind: 'trigger', depth, strong: signal || 'always', text: '', state: id, head: true, count: list.length });
			for (const entry of [...list.filter((e) => e.guard), ...list.filter((e) => !e.guard)]) {
				rows.push({ kind: 'choice', depth: depth + 1, strong: '', text: show(entry, '[else]'), signal, ...ref(entry) });
			}
		}
		visit(id, depth);
	};
	initial('__top__', 0);
	visit('__top__', 0);
	return rows;
}

/** The whole picture: rows with places, links with lanes. `measure(text, bold)` gives a width in pixels. */
export function layout(model, folded, measure, longest = Infinity) {
	const rows = outline(model, folded), at = new Map();
	const cut = (text) => (text.length > longest ? `${text.slice(0, longest - 1)}…` : text);
	rows.forEach((row, i) => {
		row.index = i;
		row.x = MARGIN + row.depth * INDENT;
		row.y = i * ROW + ROW / 2 + MARGIN / 2;
		row.shown = cut(row.text);
		row.textX = row.x + (row.kind === 'state' ? (row.foldable ? 16 : 4) : row.kind === 'choice' ? 10 : row.kind === 'initial' ? 10 : 0);
		row.strongWidth = row.strong ? measure(row.strong, true) + 5 : 0;
		row.end = row.textX + row.strongWidth + (row.shown ? measure(row.shown, false) : 0);
		if (row.kind === 'state') at.set(row.state, row);
	});
	const visible = (id) => { while (id && !at.has(id)) id = model.states[id]?.parent; return at.get(id); };
	const nets = new Map();
	for (const row of rows) {
		if (row.target === undefined) continue;
		const goal = visible(row.target);
		if (!goal) continue;
		if (!nets.has(goal)) nets.set(goal, { goal, rows: [] });
		nets.get(goal).rows.push(row);
	}
	const labels = rows.reduce((most, row) => Math.max(most, row.end), 120), lanes = [];
	const rail = (goal) => goal.y + ROW / 2 - 4;
	const links = [...nets.values()].map((net) => {
		const ys = [rail(net.goal), ...net.rows.map((r) => r.y)];
		return { ...net, rail: rail(net.goal), from: Math.min(...ys), to: Math.max(...ys) };
	}).sort((a, b) => (a.to - a.from) - (b.to - b.from) || a.from - b.from);
	for (const link of links) {
		let lane = lanes.findIndex((used) => used.every(([from, to]) => link.to + 10 < from || link.from - 10 > to));
		if (lane < 0) lane = lanes.push([]) - 1;
		lanes[lane].push([link.from, link.to]);
		link.lane = lane;
		link.x = labels + LEAD + lane * LANE;
	}
	return { rows, links, width: labels + LEAD + Math.max(1, lanes.length) * LANE + MARGIN, height: rows.length * ROW + MARGIN, rail };
}
