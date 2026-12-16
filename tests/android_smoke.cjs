const fs = require('fs');
const {execFileSync} = require('child_process');

const pkg = 'org.cigaes.binaural_player';
const adb = (...args) => execFileSync('adb', args, {encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe']});
const delay = milliseconds => Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, milliseconds);

function screen() {
	adb('shell', 'uiautomator', 'dump', '/sdcard/window.xml');
	return adb('exec-out', 'cat', '/sdcard/window.xml');
}

function waitForNode(match) {
	let xml = '';
	for (let i = 0; i < 20; i++) {
		xml = screen();
		const node = [...xml.matchAll(/<node\b[^>]*>/g)].map(x => x[0]).find(match);
		if (node)
			return node;
		delay(1000);
	}
	throw new Error('Element not found in UI: ' + xml);
}

function tap(node) {
	const bounds = node.match(/bounds="\[(\d+),(\d+)\]\[(\d+),(\d+)\]"/);
	if (!bounds)
		throw new Error('Element has no bounds: ' + node);
	const x = Math.floor((Number(bounds[1]) + Number(bounds[3])) / 2);
	const y = Math.floor((Number(bounds[2]) + Number(bounds[4])) / 2);
	adb('shell', 'input', 'tap', String(x), String(y));
}

function hasText(text) {
	return node => node.includes('text="' + text + '"');
}

const apk = fs.readdirSync('apk').find(name => name.endsWith('.apk'));
if (!apk)
	throw new Error('APK missing');
adb('install', '-r', 'apk/' + apk);
adb('shell', 'pm', 'grant', pkg, 'android.permission.POST_NOTIFICATIONS');
adb('push', 'tests/smoke.sbg', '/sdcard/Download/Binaural_smoke.sbg');
adb('shell', 'am', 'start', '-n', pkg + '/.Binaural_player_GUI');
tap(waitForNode(hasText('Open SBG file')));

let xml = screen();
if (!xml.includes('Binaural_smoke.sbg')) {
	const roots = [...xml.matchAll(/<node\b[^>]*>/g)].map(x => x[0]).find(x =>
		x.includes('content-desc="Show roots"') || x.includes('content-desc="Open navigation drawer"'));
	if (roots)
		tap(roots);
	tap(waitForNode(hasText('Downloads')));
}
tap(waitForNode(hasText('Binaural_smoke.sbg')));
waitForNode(hasText('Binaural_smoke.sbg'));
tap(waitForNode(hasText('▶')));
waitForNode(hasText('■'));
delay(3000);
const service = adb('shell', 'dumpsys', 'activity', 'services', pkg);
if (!service.includes('isForeground=true'))
	throw new Error('Playback service is not in the foreground: ' + service);
tap(waitForNode(hasText('■')));
delay(1000);
const log = adb('logcat', '-d', '-s', 'AndroidRuntime:E');
if (log.includes('FATAL EXCEPTION'))
	throw new Error('Android runtime crash: ' + log);
console.log('Android file picker and playback smoke test passed.');
