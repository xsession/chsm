// The program behind the page (chsm/service.py), reached relative to the address of the page.
export class HostError extends Error {}

export async function call(name, data = {}) {
	let answer;
	try {
		answer = await fetch(`api/${name}`, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(data) });
	} catch {
		throw new HostError('CHSM does not answer: is the program still running?');
	}
	const found = await answer.json().catch(() => ({ error: `${name}: ${answer.status}` }));
	if (!answer.ok) throw new HostError(found.error);
	return found;
}

let events = null;
/** Calls back with lists of messages from the running system (chsm/live.py). */
export function listen(callback) {
	events?.close();
	events = new EventSource('api/events');
	events.onmessage = (message) => callback(JSON.parse(message.data));
}
export function silence() {
	events?.close();
	events = null;
}
