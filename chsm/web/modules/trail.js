// Where a machine has been: states with the time spent in them, transitions with how often they were taken.
// No page in here (tests/test_trail.py runs it in node).

const KEEP = 100000;                                    // movements that "recently" can look back at

export class Trail {
	/** `map`: what chsm/live.py moves() says about the drawing. */
	constructor(map) {
		this.map = map;
		this.clear();
	}

	clear() {
		Object.assign(this, { leaf: '', since: 0, now: 0, began: null, past: [], states: new Map(), transitions: new Map(), moves: 0 });
	}

	/** The transitions that a movement went along; the nearest reading where not all is known. */
	along(from, signal, to) {
		const { moves } = this.map, known = moves[`${from} ${signal} ${to}`] || moves[`${from}  ${to}`];
		if (known) return known;
		if (signal !== '-') {
			const chosen = moves[`${from} ${signal} ?`] || moves[`${from}  ?`];
			return from !== to && chosen ? chosen : [];
		}
		if (from === to) return [];
		const some = Object.entries(moves).filter(([key]) => key.startsWith(`${from} `) && key.endsWith(` ${to}`)).flatMap(([, ids]) => ids);
		return new Set(some).size === 1 ? [some[0]] : [];   // several would be a guess
	}

	tick(now) { if (now > this.now) this.now = now; }

	/** It is in the state `to` since the time `t`; returns the transitions that brought it there. */
	move(t, to, { from = this.leaf || '-', signal = '-' } = {}) {
		if (t < this.now && this.now - t > 1) this.clear();  // the clock began again: another run
		this.tick(t);
		this.began ??= this.now;
		const ids = from === '-' ? [] : this.along(from, signal, to), changed = to !== this.leaf || ids.length > 0;
		if (!changed) return ids;
		this.leave();
		this.leaf = to;
		this.since = this.now;
		this.moves += 1;
		this.state(to).visits += 1;
		for (const id of ids) this.transitions.set(id, (this.transitions.get(id) || 0) + 1 / ids.length);
		this.past.push({ t: this.now, state: to, ids, signal });
		if (this.past.length > KEEP * 1.1) this.past.splice(0, this.past.length - KEEP);
		return ids;
	}

	state(name) {
		if (!this.states.has(name)) this.states.set(name, { time: 0, visits: 0 });
		return this.states.get(name);
	}

	leave() { if (this.leaf) this.state(this.leaf).time += this.now - this.since; }

	/** {span, states: name → {time, share, visits}, transitions: id → count}; of the last `window` seconds, or of all. */
	heat(window = Infinity) {
		const states = new Map(), transitions = new Map();
		const begin = Math.max(this.began ?? 0, this.now - window), span = Math.max(0, this.now - begin);
		const add = (name, time, visits) => {
			const s = states.get(name) || { time: 0, visits: 0 };
			s.time += time;
			s.visits += visits;
			states.set(name, s);
		};
		if (window === Infinity) {
			for (const [name, s] of this.states) add(name, s.time + (name === this.leaf ? this.now - this.since : 0), s.visits);
			for (const [id, n] of this.transitions) transitions.set(id, n);
		} else {
			let until = this.now;
			for (let i = this.past.length - 1; i >= 0 && until > begin; i -= 1) {
				const { t, state, ids } = this.past[i], inside = t >= begin;
				add(state, until - Math.max(t, begin), inside ? 1 : 0);
				if (inside) for (const id of ids) transitions.set(id, (transitions.get(id) || 0) + 1 / ids.length);
				until = t;
			}
		}
		for (const s of states.values()) s.share = span > 0 ? s.time / span : 0;
		return { span, states, transitions };
	}
}

/** The state that a name in a program stands for: LAMP_STATE_OFF and lamp_s_off are "off". */
function named(name, titles) {
	const plain = (text) => text.replace(/\W+/g, '_').toLowerCase(), at = `_${plain(name)}`;
	return [...titles].sort((a, b) => b.length - a.length).find((title) => at.endsWith(`_${plain(title)}`));
}

/** What a message of chsm/live.py says about a drawing: {to, from, signal} with the names of states, or null. */
export function reading(message, map, known) {
	const { type } = message;
	if (type === 'move') return known(message.to) ? { to: message.to, from: known(message.from) ? message.from : '-', signal: message.signal } : null;
	if (type === 'state') { const to = (message.active || []).find((name) => map.numbers.includes(name)); return to ? { to } : null; }
	if (type === 'value') { const to = message.name ? named(message.name, map.numbers) : map.numbers[message.value]; return to ? { to } : null; }
	if (type === 'handled') {                              // the log of the CRF templates: only what was handled, and where
		const at = named(message.in, map.numbers);
		if (!at) return null;
		const ways = Object.keys(map.moves).filter((key) => key.startsWith(`${at} ${message.signal} `) && !key.endsWith('?'));
		return ways.length === 1 ? { from: at, signal: message.signal, to: ways[0].split(' ')[2] } : { to: at };
	}
	return null;
}

export function seconds(t) {
	if (t < 1e-3) return `${(t * 1e6).toFixed(0)} µs`;
	if (t < 1) return `${(t * 1e3).toPrecision(3)} ms`;
	if (t < 120) return `${t.toPrecision(3)} s`;
	return t < 7200 ? `${(t / 60).toFixed(1)} min` : `${(t / 3600).toFixed(1)} h`;
}
