// Checks for BEETS GO (web/beets-go/index.html). Run: node tools/test_beets_go.js [screenshot-folder]
// Prints PASS only if every check holds. Needs Playwright with Chromium.
const { chromium } = require('playwright');
const path = require('path'), fs = require('fs');
const page_url = 'file://' + path.resolve(__dirname, '../web/beets-go/index.html');
const shots = process.argv[2];
let passed = 0, failed = 0;
const check = (ok, what) => { ok ? passed++ : (failed++, console.log('  FAIL  ' + what)); };
const section = name => console.log(name);

(async () => {
  const browser = await chromium.launch({ args: ['--autoplay-policy=no-user-gesture-required'] });
  const context = await browser.newContext({ viewport: { width: 1440, height: 900 }, acceptDownloads: true });
  // The MP3 encoder comes from a CDN. Where the CDN is out of reach, serve the same npm package from disk if LAMEJS points at it.
  if (process.env.LAMEJS) await context.route('**/lamejs@1.2.1/lame.min.js', route => route.fulfill({ path: process.env.LAMEJS, contentType: 'application/javascript' }));
  const page = await context.newPage();
  const errors = [];
  page.on('console', m => { if (m.type() === 'error') errors.push(m.text()); });
  page.on('pageerror', e => errors.push(String(e)));
  await page.goto(page_url);
  await page.waitForFunction(() => window.__beets);
  const encoderLoaded = await page.waitForFunction(() => typeof lamejs !== 'undefined', null, { timeout: 15000 }).then(() => true, () => false);

  section('1. loads clean and plays');
  check(encoderLoaded, 'MP3 encoder loads');
  await page.click('#play');
  await page.waitForTimeout(1800);
  check(await page.evaluate(() => document.querySelector('#play').getAttribute('aria-pressed')) === 'true', 'PLAY turns on');
  check(await page.evaluate(() => document.querySelectorAll('.cell.now').length) > 0, 'playhead moves across the grid');
  check(await page.evaluate(() => { const c = document.querySelector('#spec'), d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data; let lit = 0; for (let i = 3; i < d.length; i += 4) lit += d[i] > 0 ? 1 : 0; return lit; }) > 2000, 'spectrum draws');
  await page.click('#play');
  check(await page.evaluate(() => document.querySelector('#play').getAttribute('aria-pressed')) === 'false', 'STOP turns off');
  await page.keyboard.press('Tab'); await page.evaluate(() => document.activeElement.blur()); await page.keyboard.press('Space');
  check(await page.evaluate(() => document.querySelector('#play').getAttribute('aria-pressed')) === 'true', 'space bar starts playback');
  await page.keyboard.press('Space');

  const render = (setup) => page.evaluate(async (setupSrc) => {
    const B = window.__beets; B.state = B.sanitise(B.demoState());
    if (setupSrc) new Function('B', 'S', setupSrc)(B, B.state);
    const { buffer, peak, bars } = await B.renderSong();
    let sum = 0, bad = 0, max = 0; const n = buffer.length;
    for (let c = 0; c < 2; c++) { const d = buffer.getChannelData(c); for (let i = 0; i < n; i++) { const v = d[i]; if (!Number.isFinite(v)) bad++; sum += v * v; if (Math.abs(v) > max) max = Math.abs(v); } }
    return { rawPeak: peak, peak: max, rms: 10 * Math.log10(sum / (2 * n) + 1e-12), bad, seconds: n / buffer.sampleRate, bars };
  }, setup);

  section('2. the demo beat renders: right length, audible, never over full scale');
  {
    const r = await render('S.songMode = true');
    check(r.bad === 0, 'no bad samples');
    check(r.bars === 8 && Math.abs(r.seconds - (8 * 16 * 60 / 140 / 4 + 2.5)) < 0.05, `8 bars at 140 BPM is ${r.seconds.toFixed(2)} s`);
    check(r.rms > -22 && r.rms < -9, `level is sensible (${r.rms.toFixed(1)} dB)`);
    check(r.peak <= 0.9701, `output peak ${r.peak.toFixed(3)} stays under full scale`);
    check(r.rawPeak < 1.2, `the mix itself is not far over full scale before the safety trim (${r.rawPeak.toFixed(3)})`);
  }

  section('3. every kit, style, bass sound and melody sound renders audibly');
  const lists = await page.evaluate(() => { const B = window.__beets; return { kits: Object.keys(B.KITS), styles: Object.keys(B.STYLES), bass: B.BASS_SOUNDS, keys: B.KEY_SOUNDS, scales: Object.keys(B.SCALES), progs: Object.keys(B.PROGRESSIONS) }; });
  for (const kit of lists.kits) { const r = await render(`S.kit = ${JSON.stringify(kit)}; S.mute = [0,0,0,0,0,1,1]`); check(r.bad === 0 && r.rms > -40 && r.rawPeak < 1.3, `kit ${kit} (level ${r.rms.toFixed(1)} dB, peak ${r.rawPeak.toFixed(2)})`); }
  for (const style of lists.styles) { const r = await render(`B.applyStyle(${JSON.stringify(style)})`); check(r.bad === 0 && r.rms > -40 && r.rawPeak < 1.3, `style ${style} (level ${r.rms.toFixed(1)} dB, peak ${r.rawPeak.toFixed(2)})`); }
  for (const b of lists.bass) { const r = await render(`S.bassInst = ${JSON.stringify(b)}; S.mute = [1,1,1,1,1,0,1]`); check(r.bad === 0 && r.rms > -45 && r.rawPeak < 1.3, `bass ${b} (level ${r.rms.toFixed(1)} dB, peak ${r.rawPeak.toFixed(2)})`); }
  for (const k of lists.keys) { const r = await render(`S.keysInst = ${JSON.stringify(k)}; S.mute = [1,1,1,1,1,1,0]`); check(r.bad === 0 && r.rms > -50 && r.rawPeak < 1.3, `melody ${k} (level ${r.rms.toFixed(1)} dB, peak ${r.rawPeak.toFixed(2)})`); }
  {
    const r = await render('S.vol = S.vol.map(() => 100); S.master = { drive: 100, glue: 100, volume: 100 }; S.songMode = true');
    check(r.bad === 0 && r.peak <= 0.9701, `everything at maximum still exports under full scale (${r.peak.toFixed(3)})`);
    const fast = await render('S.bpm = 200; S.swing = 60'), slow = await render('S.bpm = 60');
    check(fast.bad === 0 && slow.bad === 0 && Math.abs(slow.seconds - (4 * 16 * 60 / 60 / 4 + 2.5)) < 0.05, 'fastest and slowest tempo render');
  }

  {
    const muted = await render('S.rowMute = [1,1,1,1,1,1,1]; S.mute = [0,0,0,0,0,1,1]');
    check(muted.peak < 1e-6, 'muting every drum row silences the drums');
    const a = await render('S.songMode = true'), b = await page.evaluate(async () => { const B = window.__beets; B.state = B.sanitise(B.demoState()); B.state.songMode = true; document.querySelector('#metro').click(); const r = await B.renderSong(); document.querySelector('#metro').click(); let sum = 0; const d = r.buffer.getChannelData(0); for (let i = 0; i < d.length; i++) sum += d[i] * d[i]; return 10 * Math.log10(sum / d.length + 1e-12); });
    check(Math.abs(a.rms - b) < 1.5, 'the metronome click is never in an export');
    const old = await page.evaluate(() => { const B = window.__beets, s = JSON.parse(JSON.stringify(B.demoState())); delete s.rowMute; delete s.style; delete s.kit; delete s.prog; return B.valid(s) && B.sanitise(s).rowMute.join('') === '0000000' && B.sanitise(s).style === 'TRAP'; });
    check(old, 'beats saved by the earlier version still load');
  }

  section('4. music theory is right');
  const theory = (key, scale) => page.evaluate(([key, scale]) => { const B = window.__beets; B.state = B.sanitise(B.demoState()); B.state.key = key; B.state.scale = scale; return [0,1,2,3,4,5,6].map(d => B.chordInfo(d)); }, [key, scale]);
  const names = async (key, scale) => (await theory(key, scale)).map(c => c.name).join(' ');
  const romans = async (key, scale) => (await theory(key, scale)).map(c => c.roman).join(' ');
  check(await names(0, 'MAJOR') === 'C Dm Em F G Am Bdim', 'C major: ' + await names(0, 'MAJOR'));
  check(await romans(0, 'MAJOR') === 'I ii iii IV V vi vii°', 'major numerals: ' + await romans(0, 'MAJOR'));
  check(await names(0, 'MINOR') === 'Cm Ddim Eb Fm Gm Ab Bb', 'C minor uses flats: ' + await names(0, 'MINOR'));
  check(await romans(0, 'MINOR') === 'i ii° III iv v VI VII', 'minor numerals: ' + await romans(0, 'MINOR'));
  check(await names(9, 'MINOR') === 'Am Bdim C Dm Em F G', 'A minor: ' + await names(9, 'MINOR'));
  check(await names(9, 'HARMONIC MINOR') === 'Am Bdim Caug Dm E F G#dim', 'A harmonic minor: ' + await names(9, 'HARMONIC MINOR'));
  check(await names(7, 'MAJOR') === 'G Am Bm C D Em F#dim', 'G major uses sharps: ' + await names(7, 'MAJOR'));
  check(await names(5, 'MAJOR') === 'F Gm Am Bb C Dm Edim', 'F major uses a flat: ' + await names(5, 'MAJOR'));
  check(await names(2, 'DORIAN') === 'Dm Em F G Am Bdim C', 'D dorian: ' + await names(2, 'DORIAN'));
  check(await names(4, 'PHRYGIAN') === 'Em F G Am Bdim C Dm', 'E phrygian: ' + await names(4, 'PHRYGIAN'));
  {
    const pitches = await page.evaluate(() => { const B = window.__beets; B.state = B.sanitise(B.demoState()); B.state.key = 9; B.state.scale = 'MINOR'; return { a4: B.degreeToMidi(60, 0), up: B.degreeToMidi(60, 7), penta: (B.state.scale = 'MINOR PENTATONIC', [0,1,2,3,4,5].map(d => B.degreeToMidi(60, d))) }; });
    check(pitches.a4 === 69 && pitches.up === 81, 'scale steps map to the right pitches, an octave apart');
    check(pitches.penta.join() === '69,72,74,76,79,81', 'five-note scales wrap at the octave: ' + pitches.penta.join());
  }
  for (const prog of lists.progs) {
    const r = await page.evaluate((prog) => {
      const B = window.__beets; B.state = B.sanitise(B.demoState()); const S = B.state; S.prog = B.PROGRESSIONS[prog].slice();
      let seed = 7; const rnd = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
      B.writeChords(); B.writeBass(); B.writeMelody(rnd);
      let ok = true, why = '';
      S.patterns.forEach((p, i) => {
        const tones = [S.prog[i], S.prog[i] + 2, S.prog[i] + 4].map(x => x % 7);
        const chord = p.keys[0].filter(x => x < 7).sort((a, b) => a - b).join();
        if (chord !== tones.slice().sort((a, b) => a - b).join()) { ok = false; why = 'chord ' + chord; }
        if (p.bass[0] !== S.prog[i] % 7 || p.bass[14] !== (S.prog[i] + 4) % 7) { ok = false; why = 'bass'; }
        p.keys.forEach((k, st) => k.forEach(x => {
          if (x < 0 || x > 11) { ok = false; why = 'range'; }
          if (x >= 7 && st % 4 === 0 && !tones.includes(x % 7)) { ok = false; why = 'melody note on a beat is not in the chord'; }
        }));
        if (!p.keys.some(k => k.some(x => x >= 7))) { ok = false; why = 'no melody'; }
        if (p.keys.some(k => k.length > 6)) { ok = false; why = 'too many notes'; }
      });
      return { ok, why, valid: B.valid(S) };
    }, prog);
    check(r.ok && r.valid, `progression ${prog}: chords, bass roots and melody follow the theory ${r.why}`);
  }
  {
    const kept = await page.evaluate(() => { const B = window.__beets; B.state = B.sanitise(B.demoState()); const S = B.state; S.patterns[0].keys[5].push(11); B.writeChords(); return S.patterns[0].keys[5].includes(11); });
    check(kept, 'WRITE CHORDS keeps your own top line');
  }

  section('5. the controls work');
  await page.evaluate(() => { localStorage.clear(); }); await page.reload(); await page.waitForFunction(() => window.__beets);
  {
    await page.click('#tabs button:has-text("FILE")'); await page.click('#newBeat');
    check(await page.evaluate(() => { const lis = [...document.querySelectorAll('#steps li')]; return lis.filter(l => l.classList.contains('done')).length === 0 && lis[0].classList.contains('next') && document.querySelector('#tip').textContent.includes('kick on beat 1'); }), 'an empty beat: the guide points at step 1 and says where the kick goes');
    await page.click('#drumGrid .cell >> nth=0');
    check(await page.evaluate(() => { const lis = [...document.querySelectorAll('#steps li')]; return lis[0].classList.contains('done') && lis[1].classList.contains('next'); }), 'placing a kick ticks off DRUMS and points at BASS');
    await page.click('#undo'); await page.click('#undo');
    await page.evaluate(() => { localStorage.clear(); }); await page.reload(); await page.waitForFunction(() => window.__beets);
  }
  {
    const before = await page.evaluate(() => window.__beets.state.patterns[0].drums[1][1]);
    await page.click('#drumGrid .cell >> nth=17');
    check(await page.evaluate(() => window.__beets.state.patterns[0].drums[1][1]) === 1 - before, 'tapping a drum square toggles it');
    await page.click('#tabs button:has-text("PIANO ROLL")'); await page.click('#rollBass'); await page.click('#rollGrid .cell >> nth=3');
    check(await page.evaluate(() => window.__beets.state.patterns[0].bass[3]) === 7, 'tapping a bass square places that note');
    await page.click('#rollGrid .cell >> nth=19');
    check(await page.evaluate(() => window.__beets.state.patterns[0].bass[3]) === 6, 'bass holds one note per step');
    await page.click('#rollKeys'); await page.click('#chordMode'); await page.click('#rollGrid .cell >> nth=' + (11 * 16 + 5));
    check((await page.evaluate(() => window.__beets.state.patterns[0].keys[5].slice().sort((a, b) => a - b).join())) === '0,2,4', 'chord mode places a three-note chord');
    await page.click('#rollGrid .cell >> nth=' + (11 * 16 + 5));
    check((await page.evaluate(() => window.__beets.state.patterns[0].keys[5].length)) === 0, 'tapping the chord again removes it');
    check(await page.evaluate(() => { const tags = [...document.querySelectorAll('#rollGrid .key .tag')].map(e => e.textContent); return tags.filter(t => t.includes('ROOT')).length === 2 && tags.filter(t => t.includes('CHORD')).length >= 2 && document.querySelectorAll('#rollGrid .cell.tone').length > 0; }), 'the piano roll marks the root and the chord rows');
    await page.click('#tabs button:has-text("CHANNEL RACK")');
    check(await page.evaluate(() => { const S = window.__beets.state, lanes = [...document.querySelectorAll('#drumGrid .lane')]; return lanes.length === 32 && lanes.slice(0, 16).every((d, i) => d.classList.contains('on') === (S.patterns[0].bass[i] >= 0)) && lanes.slice(16).every((d, i) => d.classList.contains('on') === (S.patterns[0].keys[i].length > 0)); }), 'the rack lanes mirror the bass and melody notes');
    await page.selectOption('#style', 'HOUSE'); await page.click('#learn');
    check(await page.evaluate(() => { const S = window.__beets.state, want = window.__beets.STYLES.HOUSE.rows.reduce((n, r) => n + r.length, 0); return document.querySelectorAll('#drumGrid .cell.ghost').length === want; }), 'SHOW WHERE HITS GO marks every hit of the chosen style');
    await page.click('#learn');
    await page.click('#drumGrid .name .m >> nth=0');
    check(await page.evaluate(() => window.__beets.state.rowMute[0]) === 1, 'the M button mutes a drum row');
    await page.click('#drumGrid .name .m >> nth=0'); await page.selectOption('#style', 'HOUSE'); await page.click('#applyStyle');
    check(await page.evaluate(() => { const S = window.__beets.state; return S.bpm === 124 && S.kit === 'HOUSE' && S.patterns[0].drums[0].join('') === '1000100010001000'; }), 'WRITE BEAT sets the kit, the tempo and four-on-the-floor kicks');
    await page.click('#undo');
    check(await page.evaluate(() => { const S = window.__beets.state; return S.bpm === 140 && S.kit === 'TRAP'; }), 'UNDO takes it back');
    await page.click('#bpmUp'); await page.click('#bpmUp');
    check(await page.evaluate(() => window.__beets.state.bpm) === 144, 'tempo buttons change the tempo');
    await page.click('#patBtns button >> nth=2');
    check(await page.evaluate(() => window.__beets.state.pat) === 2, 'pattern buttons switch pattern');
    await page.click('#tabs button:has-text("THEORY")'); await page.click('#wAll');
    check(await page.evaluate(() => { const S = window.__beets.state; return S.songMode && S.song.join() === '0,1,2,3' && S.patterns.every(p => p.bass[0] >= 0) && document.querySelector('#modeSong').getAttribute('aria-pressed') === 'true'; }), 'WRITE ALL fills four patterns and switches to SONG');
    check(await page.evaluate(() => [...document.querySelectorAll('#steps li')].filter(l => l.classList.contains('done')).length) === 4, 'the guide ticks off drums, bass, melody and arrangement');
    check(await page.evaluate(() => window.__beets.state.patterns.every(p => p.drums.some(r => r.some(x => x)))), 'after WRITE ALL every bar of the song has drums');
    {
      const r = await page.evaluate(() => {
        const B = window.__beets, keep = JSON.stringify(B.state), S = B.state;
        [1, 2, 3].forEach(i => { S.patterns[i].drums = S.patterns[i].drums.map(r => r.map(() => 0)); });
        S.patterns[2].drums[0][0] = 1;                      // C has its own beat: it must be left alone
        const filled = B.shareDrums().join(), mine = S.patterns[2].drums[0].join('') === '1000000000000000', same = JSON.stringify(S.patterns[1].drums) === JSON.stringify(S.patterns[S.pat].drums);
        S.patterns[S.pat].drums = S.patterns[S.pat].drums.map(r => r.map(() => 0)); const none = B.shareDrums().length;
        B.state = B.sanitise(JSON.parse(keep)); return { filled, mine, same, none };
      });
      check(r.filled === (await page.evaluate(() => window.__beets.state.pat) === 2 ? '1,3' : '1,3') && r.mine && r.same && r.none === 0, 'drums are copied only into patterns that have none, never over your own (' + r.filled + ')');
    }
    await page.click('#tabs button:has-text("PLAYLIST")');
    check(await page.evaluate(() => { const B = window.__beets, S = B.state, keep = S.patterns[1].drums; S.patterns[1].drums = keep.map(r => r.map(() => 0)); document.querySelector('#patBtns button').click(); const tip = document.querySelector('#tip').textContent; S.patterns[1].drums = keep; return tip; }).then(t => t.includes('Pattern B has notes but no drums')), 'the playlist tip names patterns that would play without a beat');
    await page.click('#patBtns button >> nth=2');
    await page.click('#song .clip button >> nth=0');
    check(await page.evaluate(() => window.__beets.state.song[0]) === 2, 'tapping a playlist bar paints it with the selected pattern');
    await page.click('#modePat');
    check(await page.evaluate(() => window.__beets.state.songMode) === false, 'PAT and SONG switch what plays');
    await page.click('#modeSong'); await page.click('#play'); await page.waitForTimeout(900);
    check(/^\d+\.\d\.\d$/.test(await page.evaluate(() => document.querySelector('#pos b').textContent)) && await page.evaluate(() => document.querySelectorAll('#song .clip.now').length) === 1, 'the position display and the playlist follow playback');
    check(await page.evaluate(() => document.querySelectorAll('#patBtns .sounding').length) === 1, 'the pattern that is sounding is marked');
    await page.click('#play');
    await page.click('#tabs button:has-text("PIANO ROLL")'); await page.selectOption('#scale', 'BLUES'); await page.click('#tabs button:has-text("THEORY")');
    check(await page.evaluate(() => document.querySelector('#wChords').disabled && document.querySelector('#chords p') !== null), 'scales without standard chords say so and switch the chord tools off');
    await page.click('#tabs button:has-text("MIXER")'); await page.fill('#f-KICK', '30'); await page.click('#mixer button >> nth=5');
    check(await page.evaluate(() => { const S = window.__beets.state; return S.vol[0] === 30 && S.mute[5] === 1; }), 'faders and mutes work');
  }

  section('6. saving, loading and exporting');
  {
    const saved = await page.evaluate(() => JSON.stringify(window.__beets.state));
    await page.reload(); await page.waitForFunction(() => window.__beets);
    check(await page.evaluate(() => JSON.stringify(window.__beets.state)) === saved, 'the beat is still there after a reload');
    await page.click('#tabs button:has-text("FILE")'); await page.click('#copyCode');
    const code = await page.inputValue('#code');
    await page.click('#demo'); await page.fill('#code', code); await page.click('#loadCode');
    check(await page.evaluate(() => JSON.stringify(window.__beets.state)) === saved, 'a beat code brings the whole beat back');
    for (const junk of ['hello', '', btoa('{"v":1}'), btoa(JSON.stringify({ v: 1, patterns: [1, 2, 3, 4], song: [0], bpm: 1e9, scale: 'MINOR', vol: [1,2,3,4,5,6,7], master: {} }))]) {
      await page.fill('#code', junk); await page.click('#loadCode');
      check(await page.evaluate(() => JSON.stringify(window.__beets.state)) === saved, 'a bad beat code is refused and changes nothing');
    }
    const hostile = await page.evaluate(() => { const B = window.__beets, s = JSON.parse(JSON.stringify(B.state)); s.bpm = 99999; s.kit = '<img src=x onerror=alert(1)>'; s.vol = s.vol.map(() => -50); s.patterns[0].bass[0] = 400; s.patterns[0].keys[0] = [99, -4, 3, 3, 3]; const c = B.sanitise(s); return [c.bpm, c.kit, c.vol[0], c.patterns[0].bass[0], c.patterns[0].keys[0].join()]; });
    check(hostile.join('|') === '200|TRAP|0|7|11,0,3', 'out-of-range values in a beat code are clamped: ' + hostile.join('|'));
    await page.evaluate(() => { localStorage.setItem('beets-go-v1', '{broken'); }); await page.reload(); await page.waitForFunction(() => window.__beets);
    check(await page.evaluate(() => window.__beets.valid(window.__beets.state)), 'corrupt saved data falls back to the demo beat');
    if (encoderLoaded) {
      await page.click('#tabs button:has-text("FILE")');
      const [download] = await Promise.all([page.waitForEvent('download', { timeout: 60000 }), page.click('#export')]);
      const file = await download.path(), bytes = fs.readFileSync(file);
      const mpegSync = bytes[0] === 0xff && (bytes[1] & 0xe0) === 0xe0;
      check(download.suggestedFilename().endsWith('.mp3') && bytes.length > 100000 && mpegSync, `EXPORT MP3 saves a real MP3 (${download.suggestedFilename()}, ${(bytes.length / 1024).toFixed(0)} KB)`);
      if (shots) fs.copyFileSync(file, path.join(shots, 'beets-go-demo.mp3'));
    }
  }

  section('7. fits a phone, a tablet and a desktop');
  await page.evaluate(() => { localStorage.clear(); }); await page.reload(); await page.waitForFunction(() => window.__beets);
  for (const [w, h, name] of [[390, 844, 'phone'], [768, 1024, 'tablet'], [1440, 900, 'desktop']]) {
    await page.setViewportSize({ width: w, height: h });
    for (const tab of ['CHANNEL RACK', 'PIANO ROLL', 'PLAYLIST', 'MIXER', 'THEORY', 'FILE']) {
      await page.click(`#tabs button:has-text("${tab}")`);
      const m = await page.evaluate(() => {
        const small = [...document.querySelectorAll('button, select, input[type=range]')].filter(e => e.offsetParent && (e.getBoundingClientRect().height < 43.5 || (e.tagName === 'BUTTON' && e.getBoundingClientRect().width < 43.5))).length;
        return { overflow: document.documentElement.scrollWidth - window.innerWidth, small };
      });
      check(m.overflow <= 0, `${name} ${tab}: no sideways page scroll (${m.overflow}px over)`);
      check(m.small === 0, `${name} ${tab}: every control is at least 44px (${m.small} too small)`);
    }
    await page.click('#tabs button:has-text("CHANNEL RACK")');
    if (shots) await page.screenshot({ path: path.join(shots, `beets-go-${name}.png`), fullPage: true });
  }
  if (shots) { await page.setViewportSize({ width: 390, height: 844 }); for (const [tab, name] of [['PIANO ROLL', 'roll'], ['MIXER', 'mixer'], ['PLAYLIST', 'playlist']]) { await page.click(`#tabs button:has-text("${tab}")`); await page.screenshot({ path: path.join(shots, `beets-go-phone-${name}.png`), fullPage: true }); }
    await page.setViewportSize({ width: 1440, height: 900 });
    for (const [tab, name] of [['PIANO ROLL', 'roll'], ['MIXER', 'mixer'], ['PLAYLIST', 'playlist']]) { await page.click(`#tabs button:has-text("${tab}")`); await page.screenshot({ path: path.join(shots, `beets-go-desktop-${name}.png`), fullPage: true }); } }

  check(errors.length === 0, 'no console errors: ' + errors.slice(0, 3).join(' | '));
  console.log(`\n${passed} checks passed, ${failed} failed\n${failed === 0 ? 'PASS' : 'FAIL'}`);
  await browser.close();
  process.exit(failed === 0 ? 0 : 1);
})().catch(e => { console.error(e); process.exit(1); });
