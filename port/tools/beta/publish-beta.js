#!/usr/bin/env node
// Publish a beta build: a Windows build that anyone can get by choosing Beta in the launcher's Version box. The
// files go to the public repository as a pre-release tagged vX.Y.Z-<line>.N; the updater (update-windows.ps1,
// -Channel beta) offers the newest of them. The launcher only follows the line "beta".
//
//   node publish-beta.js <line> --next
//       Say which version the next build of this line must be stamped with (HALO3_VERSION), and stop.
//
//   node publish-beta.js <line> --dist <folder> [--notes "<what changed>" | --notes-file <file>]
//       Publish the build in <folder>: Halo3-Setup.exe, Halo3-Windows-Portable.zip, Halo3-x86_64.AppImage and their
//       .sha256 files (and the Linux .tar.gz when it is there), as port/build/container/build.sh makes them (targets
//       windows-exe, windows-zip and appimage).
//
//   node publish-beta.js <line> --build "<command>" [--dist <folder>] [--notes ...]
//       The same, building first: <command> is run with HALO3_VERSION set to the build's version and must leave
//       those files in <folder> (default: build-pc/dist).
//
//   <line> is the build line, "beta".
//
// Options:  --base X.Y.Z       the release this beta is heading for (default: one minor version after the newest
//                              release, or the line's own while that is still ahead of the releases)
//           --source <commit>  also publish the source the build was made from (a branch, a commit, or HEAD): it
//                              is pushed to the repository as the branch <line>, and the build is tagged there
//           --dry-run          check everything and say what would happen; publish nothing
// Environment: HALO3_BETA_REPO (where the beta builds go; default the public repository),
//              HALO3_PUBLIC_REPO (default madebyjordan/halo-3-reloaded),
//              HALO3_OLD_BETA_REPO (default madebyjordan/halo-3-reloaded-beta: the private repository the betas went
//              to while they needed an access code; its builds still count when the next number is chosen)
//
// Versions: a beta build is vX.Y.Z-<line>.N. A launcher that follows the line takes every newer N; it goes back to
// the releases when release vX.Y.Z (or a later one) is out, because the beta has become that release by then.
// Needs the GitHub command line tool (gh), signed in to an account that can write to the repository.
'use strict';

const crypto = require('crypto');
const fs = require('fs');
const path = require('path');
const zlib = require('zlib');
const { spawnSync } = require('child_process');

const PUBLIC_REPO = process.env.HALO3_PUBLIC_REPO || 'madebyjordan/halo-3-reloaded';
const BETA_REPO = process.env.HALO3_BETA_REPO || PUBLIC_REPO;
const OLD_BETA_REPO = process.env.HALO3_OLD_BETA_REPO ?? 'madebyjordan/halo-3-reloaded-beta';
// Windows (installer and portable zip) and Linux (the AppImage, which updates itself; the .tar.gz is for people who
// unpack it by hand). The Flatpak is left out: its copies are updated by their store, never to a beta.
const FILES = ['Halo3-Setup.exe', 'Halo3-Setup.exe.sha256', 'Halo3-Windows-Portable.zip', 'Halo3-Windows-Portable.zip.sha256',
    'Halo3-x86_64.AppImage', 'Halo3-x86_64.AppImage.sha256'];

function fail(text) {
    console.error('publish-beta: ' + text);
    process.exit(1);
}

const opt = { line: '', next: false, dist: '', notes: '', notesFile: '', build: '', base: '', source: '', dry: false };
for (let i = 2; i < process.argv.length; i++) {
    const a = process.argv[i];
    const value = () => (i + 1 < process.argv.length ? process.argv[++i] : fail(`${a} needs a value`));
    if (a === '--next') opt.next = true;
    else if (a === '--dry-run') opt.dry = true;
    else if (a === '--source') opt.source = value();
    else if (a === '--dist') opt.dist = value();
    else if (a === '--notes') opt.notes = value();
    else if (a === '--notes-file') opt.notesFile = value();
    else if (a === '--build') opt.build = value();
    else if (a === '--base') opt.base = value().replace(/^v/, '');
    else if (!a.startsWith('-') && !opt.line) opt.line = a;
    else fail(`unknown option ${a}`);
}
if (!/^[a-z][a-z0-9]{0,15}$/.test(opt.line)) {
    console.error(fs.readFileSync(__filename, 'utf8').split('\n').slice(1, 30).map((l) => l.replace(/^\/\/ ?/, '')).join('\n'));
    process.exit(2);
}
if (opt.base && !/^\d{1,4}\.\d{1,4}\.\d{1,4}$/.test(opt.base))
    fail('--base is a version such as 0.20.0');

function gh(args, { allowFail = false, input } = {}) {
    const r = spawnSync('gh', args, { encoding: 'utf8', input, maxBuffer: 64 * 1048576 });
    if (r.error)
        fail(`the GitHub command line tool (gh) could not be run: ${r.error.message}`);
    if (r.status !== 0 && !allowFail)
        fail(`gh ${args.slice(0, 3).join(' ')} failed:\n${r.stderr.trim()}`);
    return r.status === 0 ? r.stdout : null;
}

const numbers = (v) => v.split('.').map(Number);
const ahead = (a, b) => { // is version a after version b
    const x = numbers(a), y = numbers(b);
    for (let i = 0; i < 3; i++)
        if (x[i] !== y[i])
            return x[i] > y[i];
    return false;
};

// The newest release everyone has, and the builds this line has had.
const releases = JSON.parse(gh(['api', `repos/${PUBLIC_REPO}/releases?per_page=100`]));
let latest = '0.0.0';
for (const r of releases) {
    const m = /^v?(\d+\.\d+\.\d+)$/.exec(r.tag_name || '');
    if (m && !r.draft && !r.prerelease && ahead(m[1], latest))
        latest = m[1];
}
// Builds in the old private repository count too, so a number is never given twice.
const builds = BETA_REPO === PUBLIC_REPO ? releases.slice() : JSON.parse(gh(['api', `repos/${BETA_REPO}/releases?per_page=100`]));
if (OLD_BETA_REPO && OLD_BETA_REPO !== BETA_REPO) {
    const old = gh(['api', `repos/${OLD_BETA_REPO}/releases?per_page=100`], { allowFail: true });
    if (old)
        builds.push(...JSON.parse(old));
}
let lineBase = '';
const taken = new Map(); // base -> highest N, drafts included
for (const r of builds) {
    const m = /^v(\d+\.\d+\.\d+)-([a-z][a-z0-9]{0,15})\.(\d+)$/.exec(r.tag_name || '');
    if (!m || m[2] !== opt.line)
        continue;
    taken.set(m[1], Math.max(taken.get(m[1]) || 0, +m[3]));
    if (!lineBase || ahead(m[1], lineBase))
        lineBase = m[1];
}

let base = opt.base;
if (!base) {
    const [major, minor] = numbers(latest);
    base = lineBase && ahead(lineBase, latest) ? lineBase : `${major}.${minor + 1}.0`;
}
if (!ahead(base, latest))
    fail(`a beta for ${base} would never reach anyone: release v${latest} is already out, and a launcher prefers a ` +
        `release that is as new as its beta. Use a later --base (or leave --base out).`);
if (lineBase && ahead(lineBase, base))
    fail(`the "${opt.line}" line already has builds for ${lineBase}; a build for ${base} would be older than those.`);
const tag = `v${base}-${opt.line}.${(taken.get(base) || 0) + 1}`;

if (opt.next) {
    console.log(tag);
    process.exit(0);
}

const dist = path.resolve(opt.dist || path.join('build-pc', 'dist'));
if (opt.build) {
    console.log(`Building ${tag} ...`);
    const r = spawnSync(opt.build, { shell: true, stdio: 'inherit', env: { ...process.env, HALO3_VERSION: tag, HALO3_BETA_DIST: dist } });
    if (r.status !== 0)
        fail('the build did not finish; nothing was published.');
} else if (!opt.dist) {
    fail('say where the build is (--dist <folder>), or how to make it (--build "<command>").');
}

// The version a zip was stamped with: its VERSION file.
function zipVersion(file) {
    const zip = fs.readFileSync(file);
    let end = zip.length - 22;
    while (end >= 0 && zip.readUInt32LE(end) !== 0x06054b50)
        end--;
    if (end < 0)
        fail(`${file} is not a zip file.`);
    let at = zip.readUInt32LE(end + 16);
    for (let n = zip.readUInt16LE(end + 10); n > 0 && zip.readUInt32LE(at) === 0x02014b50; n--) {
        const method = zip.readUInt16LE(at + 10), packed = zip.readUInt32LE(at + 20);
        const nameLength = zip.readUInt16LE(at + 28), extra = zip.readUInt16LE(at + 30), comment = zip.readUInt16LE(at + 32);
        const local = zip.readUInt32LE(at + 42);
        if (zip.toString('latin1', at + 46, at + 46 + nameLength) === 'VERSION') {
            const data = local + 30 + zip.readUInt16LE(local + 26) + zip.readUInt16LE(local + 28);
            const bytes = zip.subarray(data, data + packed);
            return (method === 0 ? bytes : zlib.inflateRawSync(bytes)).toString('utf8').trim();
        }
        at += 46 + nameLength + extra + comment;
    }
    return '';
}

const archive = `Halo3-${tag}-Linux-x86_64.tar.gz`;
if (fs.existsSync(path.join(dist, archive)) && fs.existsSync(path.join(dist, archive + '.sha256')))
    FILES.push(archive, archive + '.sha256');
for (const name of FILES)
    if (!fs.existsSync(path.join(dist, name)))
        fail(`${path.join(dist, name)} is missing. A beta needs all of: ${FILES.join(', ')}.`);
for (const name of FILES.filter((n) => !n.endsWith('.sha256'))) {
    const wanted = fs.readFileSync(path.join(dist, name + '.sha256'), 'utf8').trim().split(/\s+/)[0].toLowerCase();
    const hash = crypto.createHash('sha256');
    const fd = fs.openSync(path.join(dist, name), 'r');
    const piece = Buffer.alloc(1 << 20);
    for (let n; (n = fs.readSync(fd, piece, 0, piece.length, null)) > 0;)
        hash.update(piece.subarray(0, n));
    fs.closeSync(fd);
    if (hash.digest('hex') !== wanted)
        fail(`${name} does not match ${name}.sha256: the build in ${dist} is not whole.`);
}
const stamped = zipVersion(path.join(dist, 'Halo3-Windows-Portable.zip'));
if (stamped !== tag)
    fail(`the build in ${dist} is stamped "${stamped || 'nothing'}", but the next "${opt.line}" build is ${tag}.\n` +
        `Build it with HALO3_VERSION=${tag} (a launcher refuses a package whose version is not the one it was told of).`);

let notes = opt.notes;
if (opt.notesFile)
    notes = fs.readFileSync(opt.notesFile, 'utf8');
notes = notes.trim() || `Build ${tag.split('.').pop()} of this beta.`;

const size = (name) => (fs.statSync(path.join(dist, name)).size / 1048576).toFixed(1) + ' MB';
console.log(`${tag} -> ${BETA_REPO} (pre-release)`);
console.log(`  Halo3-Setup.exe ${size('Halo3-Setup.exe')}, Halo3-Windows-Portable.zip ${size('Halo3-Windows-Portable.zip')}`);
console.log(`  newest release for everyone: v${latest}`);
if (opt.dry) {
    console.log('Dry run: nothing was published.');
    process.exit(0);
}

const create = ['release', 'create', tag, '-R', BETA_REPO, '--draft', '--prerelease', '--title', tag, '--notes-file', '-'];
if (opt.source) {
    // The source this build was made from, next to it. Not forced: a branch that went back in time stops the publish.
    const git = (args) => {
        const r = spawnSync('git', args, { encoding: 'utf8' });
        if (r.status !== 0)
            fail(`git ${args.join(' ')} failed:\n${r.stderr.trim()}`);
        return r.stdout.trim();
    };
    const ref = opt.source;
    const commit = git(['rev-parse', '--verify', `${ref}^{commit}`]);
    if (ref === 'HEAD' && git(['status', '--porcelain', '--untracked-files=no']))
        fail('--source HEAD keeps the commit you are on, but there are changes that are not committed. Commit them first.');
    git(['push', `https://github.com/${BETA_REPO}.git`, `${commit}:refs/heads/${opt.line}`]);
    create.push('--target', commit);
    console.log(`  source (${commit.slice(0, 9)}) kept as the branch "${opt.line}" of ${BETA_REPO}`);
}

// As a draft first, so that no launcher is offered a build whose files are still on their way up.
gh([...create, ...FILES.map((name) => path.join(dist, name))], { input: notes + '\n' });
const made = JSON.parse(gh(['api', `repos/${BETA_REPO}/releases?per_page=100`])).find((r) => r.tag_name === tag);
const up = made ? made.assets.filter((a) => a.state === 'uploaded').map((a) => a.name).sort() : [];
if (up.join() !== [...FILES].sort().join())
    fail(`not every file arrived (${up.join(', ') || 'none'}). The build is still a draft that nobody is offered; ` +
        `delete it (gh release delete ${tag} -R ${BETA_REPO} --yes) and publish again.`);
gh(['release', 'edit', tag, '-R', BETA_REPO, '--draft=false', '--prerelease']);

console.log(`Published ${tag}.`);
console.log(`Everyone whose launcher follows the beta gets it the next time it looks (it looks every time it opens).`);
