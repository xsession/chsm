// CHSM in debug sessions: starts CHSM (Python), shows its editor beside the code, and lets a Follower tell it the states.
'use strict';
const { spawn } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const vscode = require('vscode');
const { Follower, machine } = require('./follower.js');

const followers = new Map(), panels = new Map();
let server = null, status = null, output = null;

const settings = () => vscode.workspace.getConfiguration('chsm.debug', vscode.workspace.workspaceFolders?.[0]?.uri);
const folder = () => vscode.workspace.workspaceFolders?.[0]?.uri.fsPath || process.cwd();
const full = (file) => path.resolve(folder(), file.replace(/\$\{workspaceFolder\}/g, folder()));
const machines = () => settings().get('machines').filter((m) => m?.drawing && m?.variable);
const say = (text) => vscode.window.showWarningMessage(text);

// CHSM itself ------------------------------------------------------------------------------------------------------------
function home() {
	const set = settings().get('home');
	return [set && full(set), path.join(__dirname, '..')].find((p) => p && fs.existsSync(path.join(p, 'chsm', 'service.py')));
}

/** The address of the running CHSM; it is started when it is needed. */
function address() {
	server ??= new Promise((resolve, reject) => {
		const where = home(), env = { ...process.env, PYTHONUNBUFFERED: '1', PYTHONDONTWRITEBYTECODE: '1' };
		if (where) env.PYTHONPATH = [where, process.env.PYTHONPATH].filter(Boolean).join(path.delimiter);
		const roots = [...(vscode.workspace.workspaceFolders || []).map((f) => f.uri.fsPath), ...machines().map((m) => path.dirname(full(m.drawing)))].flatMap((f) => ['--root', f]);
		const child = spawn(settings().get('python') || (process.platform === 'win32' ? 'python' : 'python3'), ['-m', 'chsm', 'edit', '--no-browser', ...roots], { cwd: folder(), env });
		let text = '';
		const heard = (data) => {
			output.append(String(data));
			text += data;
			const found = /http:\/\/127\.0\.0\.1:\d+/.exec(text);
			if (found) resolve({ url: found[0], child });
		};
		child.stdout.on('data', heard);
		child.stderr.on('data', heard);
		child.on('error', reject);
		child.on('exit', () => { server = null; reject(new Error(text.trim().split('\n').pop() || 'it ended')); });
	}).catch((error) => {
		server = null;
		vscode.window.showErrorMessage(`CHSM did not start: ${error.message}. The settings chsm.debug.python and chsm.debug.home say how.`);
		throw error;
	});
	return server;
}

async function report(data) {
	const { url } = await address();
	const answer = await fetch(`${url}/api/live_feed`, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(data) }).catch(() => null);
	return answer?.ok ? answer.json() : null;
}

// what the user sees -------------------------------------------------------------------------------------------------------
async function show(entry) {
	const { name, drawing } = machine(entry);
	if (panels.has(name)) return panels.get(name).reveal(undefined, true);
	const { url } = await address();
	const beside = panels.size ? [...panels.values()][0].viewColumn : vscode.ViewColumn.Beside;
	const panel = vscode.window.createWebviewPanel('chsm.debug', `${name} – CHSM`, { viewColumn: beside, preserveFocus: true }, { enableScripts: true, retainContextWhenHidden: true });
	const { kind } = vscode.window.activeColorTheme, light = kind === vscode.ColorThemeKind.Light || kind === vscode.ColorThemeKind.HighContrastLight;
	const base = String(await vscode.env.asExternalUri(vscode.Uri.parse(url))).replace(/\/$/, '');
	const page = `${base}/?${new URLSearchParams({ open: full(drawing), live: 'debugger', machine: name, theme: light ? 'light' : 'dark' })}`;
	panel.webview.html = `<!DOCTYPE html><html><head><meta charset="utf-8">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; frame-src ${base}; style-src 'unsafe-inline'">
<style>html, body, iframe { margin: 0; padding: 0; width: 100%; height: 100vh; border: 0; display: block; overflow: hidden; }</style></head>
<body><iframe src="${page.replace(/&/g, '&amp;')}" allow="clipboard-read; clipboard-write"></iframe></body></html>`;
	panels.set(name, panel);
	panel.onDidDispose(() => panels.delete(name));
	return undefined;
}

/** The source first: the drawing goes beside it. */
function source() {
	if (vscode.window.visibleTextEditors.length) return undefined;
	return new Promise((done) => {
		const wait = vscode.window.onDidChangeVisibleTextEditors(end), timer = setTimeout(end, 5000);
		function end() { wait.dispose(); clearTimeout(timer); done(); }
	});
}

const states = new Map();
function shown(name, text) {
	states.set(name, text.replace(/^\w*_STATE_|^.*::/, ''));
	status.text = `$(type-hierarchy-sub) ${[...states].map(([n, t]) => `${n}: ${t}`).join('  ')}`;
	status.show();
}

async function begin(follower) {
	const wanted = machines();
	if (!wanted.length) return;
	follower.follow(wanted);
	await source();
	if (follower.ended) return;
	for (const entry of wanted) await show(entry);
	const { session } = follower, reads = wanted.some((m) => !m.trace);
	if (reads && session.type === 'cortex-debug' && !session.configuration.liveWatch?.enabled) {
		output.appendLine('The state is read only when the program stops. To see it while it runs, add to the configuration in launch.json: "liveWatch": {"enabled": true, "samplesPerSecond": 4}');
	}
}

// commands -------------------------------------------------------------------------------------------------------------------
async function follow() {
	const files = await vscode.workspace.findFiles('**/*.html', '**/{node_modules,build,.git}/**', 2000), drawings = [];
	for (const file of files) if ((await fs.promises.readFile(file.fsPath, 'utf8').catch(() => '')).includes('chsm-json-data')) drawings.push(vscode.workspace.asRelativePath(file, false));
	if (!drawings.length) return say('CHSM: no drawing of a state machine was found in this folder.');
	const drawing = await vscode.window.showQuickPick(drawings.sort(), { title: 'Which state machine?', placeHolder: 'its drawing' });
	if (!drawing) return undefined;
	const variable = await vscode.window.showInputBox({ title: 'Which variable is it?', prompt: 'as the debugger names it: oven, \'main.c\'::oven, motors[1]', value: path.basename(drawing, path.extname(drawing)) });
	if (!variable) return undefined;
	await settings().update('machines', [...machines().filter((m) => m.variable !== variable), { drawing, variable }], vscode.workspace.workspaceFolders ? vscode.ConfigurationTarget.Workspace : vscode.ConfigurationTarget.Global);
	const follower = followers.get(vscode.debug.activeDebugSession?.id);
	if (follower) return begin(follower);
	return vscode.window.showInformationMessage(`CHSM follows ${variable} from the next debug session on.`);
}

function activate(context) {
	output = vscode.window.createOutputChannel('CHSM');
	status = vscode.window.createStatusBarItem(vscode.StatusBarAlignment.Left, 10);
	Object.assign(status, { name: 'CHSM', command: 'chsm.debug.show', tooltip: 'States of the program: show the drawings' });
	context.subscriptions.push(output, status,
		vscode.commands.registerCommand('chsm.debug.follow', follow),
		vscode.commands.registerCommand('chsm.debug.show', async () => { if (!machines().length) return follow(); for (const m of machines()) await show(m); return undefined; }),
		vscode.debug.registerDebugAdapterTrackerFactory('*', {
			createDebugAdapterTracker(session) {
				if (session.parentSession && session.type !== 'cortex-debug') return undefined;
				const follower = new Follower(session, { report: (data) => report(data).catch(() => null), say, shown, period: settings().get('period') });
				followers.set(session.id, follower);
				return {
					onWillStartSession: () => { states.clear(); begin(follower).catch((error) => output.appendLine(error.message)); },
					onWillReceiveMessage: (m) => follower.request(m),
					onDidSendMessage: (m) => follower.message(m),
					onWillStopSession: () => follower.end(),
					onExit: () => follower.end(),
				};
			},
		}),
		vscode.debug.onDidTerminateDebugSession((session) => { followers.get(session.id)?.end(); followers.delete(session.id); if (!followers.size) status.hide(); }),
		{ dispose: () => server?.then(({ child }) => child.kill()).catch(() => {}) });
	return { followers, panels, address };                     // for tests
}

module.exports = { activate };
