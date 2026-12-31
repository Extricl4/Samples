// How the sounds are sorted, named and grouped. The plugin runs this file as it is.
const KEYS = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
// ---- how sounds are sorted: category > subcategory, taken from file and folder names
const CATS = {
  Drums: ['Drums', { Hits: ['Kicks', 'Snares', 'Claps', 'Rims and snaps', 'Hi-hats', 'Open hats', 'Cymbals', 'Fills and rolls', 'Percussion', 'Shakers'], Loops: ['Full loops', 'Top loops', 'Percussion loops', 'Breaks', 'Build-ups'] }],
  Bass: ['808s and bass', { '': ['808s', 'Bass', 'Acoustic bass', 'Sub bass', 'Growls and reeses'] }],
  Melody: ['Melodies', { Loops: ['Full melodies'], Instruments: ['Piano', 'Keys and Rhodes', 'Bells and mallets', 'Strings', 'Harps', 'Flutes and brass', 'Synths', 'Lead melodies', 'Arps and plucks', 'Chords', 'Asian instruments'] }],
  Guitar: ['Guitars', { Riffs: ['Heavy riffs', 'Light riffs', 'Palm mutes', 'Breakdowns', 'Grooves'], Parts: ['Lead', 'Rhythm', 'Clean', 'Acoustic', 'Other guitar', 'Single notes', 'Single chords', 'Noises and slides'] }],
  Vocal: ['Vocals', { '': ['Acapellas', 'Vocal loops', 'Phrases and shouts', 'Lead vocals', 'Harmonies and ad-libs', 'Choirs'] }],
  Texture: ['Pads and textures', { '': ['Pads', 'Drones', 'Atmospheres', 'Ambience', 'Tonal textures', 'Rhythmic textures', 'Granular', 'Rain and nature', 'Foley', 'Metal', 'Smashed things', 'Vinyl and tape'] }],
  FX: ['Effects', { Transitions: ['Going up', 'Long risers', 'Short risers', 'Going down', 'Sub drops', 'Sweeps and swells', 'Whooshes', 'Reverses'], Hits: ['Impacts', 'Braams', 'Accents', 'Combos'], Loops: ['Ticking loops', 'Pulse loops', 'Impact loops', 'Tension loops'], More: ['Abstract', 'Synth effects', 'Scratches and stops', 'Glitches and zaps', 'Guns and cars', 'Other effects'] }],
  Track: ['Full tracks', { '': ['Kit mixes', 'Band songs', 'Cinematic', 'Piano pieces', 'Example mixes'] }],
  MIDI: ['MIDI', { Parts: ['Full melodies', 'Chords', 'Melody parts', 'Basslines', 'Drum patterns', 'Full songs'], Moods: ['Dark', 'Dreamy and romantic', 'Energetic', 'Nostalgic', 'Upbeat', 'Sad and emotional'], Styles: ['Lofi', 'R&B', 'Rap and hip hop', 'Trap'] }],
  Preset: ['Serum presets', { '': ['Bass', 'Leads and synths', 'Pads and textures', 'Arps and plucks'] }],
  Other: ['Other', { '': ['Other'] }]
};
const flat = t => ' ' + t.toLowerCase().replace(/[_\-–.()\[\]\/,&+!'’]+/g, ' ').replace(/\s+/g, ' ').trim() + ' ';
// what one word in a name means; the earliest word in the name wins
const WORDS = [
  ['Drums', 'Open hats', /\bopen ?hats?\d*\b|\bhats? (\w+ )*?open\b/], ['Drums', 'Hi-hats', /\b(hi ?|closed ?)?hats?\d*\b|\bhh\b|\b\w* ?shuffle\b/], ['Drums', 'Kicks', /\bkicks?\d*\b/], ['Drums', 'Snares', /\bsnares?\d*\b/], ['Drums', 'Claps', /\bclaps?\d*\b/], ['Drums', 'Rims and snaps', /\brim(shot)?s?\d*\b|\bsnaps?\d*\b/], ['Drums', 'Cymbals', /\bcymbals?\d*\b|\bcrash(es)?\d*\b|\brides?\d*\b|\bchinas?\b/], ['Drums', 'Fills and rolls', /\b(\w+ )?(fills?|rolls?)\b|\btoms?\d*\b/], ['Drums', 'Shakers', /\bshakers?\d*\b|\btamb(ourine)?s?\b/], ['Drums', 'Percussion', /\bpercs?\d*\b|\bpercussions?\d*\b|\bcow ?bells?\d*\b|\bbongos?\b|\bcongas?\b|\btriangle\b|\bbodhran\b|\bclaves?\b|\bstomps?\b|\bdonk\b|\bblocks?\b/], ['Drums', 'Breaks', /\bbreaks?\b(?! (synth|pluck))/], ['Drums', 'Top loops', /\btops?\b/], ['Drums', 'Full loops', /\bdrums?\b/],
  ['Bass', '808s', /\b808s?\b/], ['Bass', 'Growls and reeses', /\breese\b|\bgrowls?\b|\bwubs?\b|\bneuro\b|\bwobble\b/], ['Bass', 'Sub bass', /\bsubs?\b/], ['Bass', 'Acoustic bass', /\b(upright|live|electric|acoustic|picked) bass\b|\bbass guitar\b/], ['Bass', 'Bass', /\b\w* ?bass(line)?\d*\b/],
  ['Guitar', 'Noises and slides', /\bfeedback\b|\bscrape\b|\bpick slide\b|\bguitar (harmonics|muting)\b/], ['Guitar', 'Acoustic', /\b(acoustic|nylon) guitar\b/], ['Guitar', 'Lead', /\bguitar (\w+ )?(lead|melody|octaves|solo)\b|\blead guitar\b/], ['Guitar', 'Clean', /\bguitar (clean|intro)\b/], ['Guitar', 'Rhythm', /\bguitar (rhythm|l|r|chords?)\b/], ['Guitar', 'Other guitar', /\briffs?\b|\b\w* ?guitars?\d*\b/],
  ['Vocal', 'Harmonies and ad-libs', /\bharmon(y|ie|ies)\b|\badlibs?\b|\bback(ground)? vocals?\b|\bduplex\b/], ['Vocal', 'Choirs', /\bchoirs?\b|\bchants?\b/], ['Vocal', 'Lead vocals', /\blead vocals?\b/], ['Vocal', 'Phrases and shouts', /\bfemale sfx\b/], ['Vocal', 'Vocal loops', /\b\w* ?vocals?\d*\b|\bvox\b|\bvoice\b|\bshouts?\b|\bchops\b/],
  ['Texture', 'Pads', /\b\w* ?pads?\d*\b|\bharmonic wobble\b/], ['Texture', 'Tonal textures', /\b(\w+ )?textures?\d*\b/], ['Texture', 'Drones', /\bdrones?\b/], ['Texture', 'Ambience', /\bambi[ea]n\w*\b/], ['Texture', 'Atmospheres', /\batmo\w*\b/], ['Texture', 'Foley', /\bfoley\b/], ['Texture', 'Vinyl and tape', /\bvinyl\b(?! scratch)|\btape\b/],
  ['Melody', 'Keys and Rhodes', /\b(electric piano|rhodes?|organs?|ep|clav|harpsichord|\w* ?keys?\d*)\b/], ['Melody', 'Piano', /\b\w* ?pianos?\d*\b/], ['Melody', 'Bells and mallets', /\bbells?\d*\b|\bmallets?\b|\bchimes?\b|\bmarimba\b|\bcelesta\b|\bdulcitone\b|\bkalimba\b|\bmusic box\b|\bxylo\w*\b|\bglock\w*\b/], ['Melody', 'Strings', /\bstrings?\d*\b|\bviolins?\b|\bcellos?\b|\borchestra\b/], ['Melody', 'Harps', /\bharps?\b/], ['Melody', 'Flutes and brass', /\bflutes?\d*\b|\bwhistle\b|\brecorder\b|\bbrass\w*\b|\bhorns?\b|\bwinds?\b|\btrumpets?\b|\bsax\b|\bwoodwinds?\b|\bclarinets?\b/], ['Melody', 'Arps and plucks', /\barps?\d*\b|\bplucks?\d*\b|\bplucked\b/], ['Melody', 'Lead melodies', /\bleads?\d*\b|\btop melody\b/], ['Melody', 'Chords', /\bchords?\w*\b|\bstabs?\d*\b/], ['Melody', 'Synths', /\bsynths?\d*\b|\bsytnh\b|\bserum\b|\b\w*saw\b|\bpoly\b|\bsine\b|\bpolysynth\b/], ['Melody', 'Full melodies', /\bmelod\w*\b|\bsamples?\b|\bmusic\b/],
  ['FX', 'Going up', /\brisers?\d*\b|\bbuild\w*\b|\bup ?lifter\b|\btransition up\b/], ['FX', 'Going down', /\bdown ?(lifters?|shifters?)\b|\btransition down\b|\bdown \d/], ['FX', 'Sub drops', /\bsub ?(drops?|booms?)\b/], ['FX', 'Braams', /\bbraa*ms?\b/], ['FX', 'Ticking loops', /\bticking\b/], ['FX', 'Pulse loops', /\bpulse loops?\b/], ['FX', 'Impact loops', /\bimpact loops?\b/], ['FX', 'Whooshes', /\bwhoosh(es)?\b|\bfly ?by\b|\bpass(ing)? by\b/], ['FX', 'Reverses', /\breverses?\b/], ['FX', 'Sweeps and swells', /\bsweeps?\b|\bswells?\b|\btransition\b/], ['FX', 'Impacts', /\bimpacts?\d*\b|\bexplosion\b/], ['FX', 'Accents', /\baccents?\b|\bear candy\b/], ['FX', 'Combos', /\bcombos?\b/], ['FX', 'Guns and cars', /\bgun ?shots?\d*\b|\bcars?\b|\btires?\b/], ['FX', 'Scratches and stops', /\bscratch\b|\bstop\b|\brewind\b/], ['FX', 'Glitches and zaps', /\bzap\b|\bglitch\b|\blasers?\b|\bufo\b/], ['FX', 'Other effects', /\bs?fx\d*\b|\bnoise\b(?! wub)/]
];
// folders that say it outright
const FOLD = [
  [/\bbraams?\b/, 'FX', 'Braams'], [/\bdrones?\b/, 'Texture', 'Drones'], [/\batmospheres?\b/, 'Texture', 'Atmospheres'], [/\bfoley\b/, 'Texture', 'Foley'], [/\bwhoosh(es)?\b/, 'FX', 'Whooshes'], [/^ reverses? $/, 'FX', 'Reverses'], [/\bsub ?(drops?|booms?|impacts?)\b/, 'FX', 'Sub drops'], [/\bdown ?(shifters?|lifters?)\b/, 'FX', 'Going down'], [/\bticking loops?\b/, 'FX', 'Ticking loops'], [/\bpulse loops?\b/, 'FX', 'Pulse loops'], [/\bimpact loops?\b/, 'FX', 'Impact loops'], [/\bs?fx loops?\b/, 'FX', 'Tension loops'], [/^ harps? $/, 'Melody', 'Harps'], [/^ (horns?|brass) $/, 'Melody', 'Flutes and brass'],
  [/\bbuild ?ups?\b/, 'Drums', 'Build-ups'], [/\btop loops?\b/, 'Drums', 'Top loops'], [/\bperc\w* loops?\b/, 'Drums', 'Percussion loops'], [/^ breaks $/, 'Drums', 'Breaks'], [/\bdrum loops?\b/, 'Drums', 'Full loops'],
  [/^ (hi ?)?hats? $/, 'Drums', 'Hi-hats'], [/^ open hats? $/, 'Drums', 'Open hats'], [/^ kicks? $/, 'Drums', 'Kicks'], [/^ snares?( n claps)? $/, 'Drums', 'Snares'], [/^ claps? $/, 'Drums', 'Claps'], [/^ (snaps?|rims?) $/, 'Drums', 'Rims and snaps'], [/^ (cymbals?|crash(es)?|rides?) $/, 'Drums', 'Cymbals'], [/^ shakers? $/, 'Drums', 'Shakers'], [/^ (perc|percussion) $/, 'Drums', 'Percussion'],
  [/\b808/, 'Bass', '808s'], [/^ acoustic $/, 'Bass', 'Acoustic bass'], [/\bbass\b/, 'Bass', 'Bass'],
  [/\bheavy riffs?\b/, 'Guitar', 'Heavy riffs'], [/\blight riffs?\b/, 'Guitar', 'Light riffs'], [/\bguitar grooves?\b/, 'Guitar', 'Grooves'], [/^ guitars? $/, 'Guitar', 'Other guitar'],
  [/\basia\b/, 'Melody', 'Asian instruments'], [/\bchord chops?\b/, 'Melody', 'Chords'], [/^ bells? $|\bmallets?\b/, 'Melody', 'Bells and mallets'], [/\bpianos?\b/, 'Melody', 'Piano'], [/^ (keys|rhodes) $/, 'Melody', 'Keys and Rhodes'], [/\bstrings?\b/, 'Melody', 'Strings'], [/\bwoodwinds?\b/, 'Melody', 'Flutes and brass'], [/\bsynths? $/, 'Melody', 'Synths'],
  [/\bgranular\b/, 'Texture', 'Granular'], [/\brhythmic\b/, 'Texture', 'Rhythmic textures'], [/\btonal textures?\b|\bexperimental\b/, 'Texture', 'Tonal textures'], [/^ pads? $/, 'Texture', 'Pads'], [/\bambient\b|\btextures?\b|\bfield recordings?\b/, 'Texture', 'Ambience'],
  [/\bacap/, 'Vocal', 'Acapellas'], [/\bphrases?\b/, 'Vocal', 'Phrases and shouts'], [/\bvocals?\b/, 'Vocal', 'Vocal loops'], [/\bcaribbean\b|\bsouth america\b/, 'Vocal', 'Vocal loops'],
  [/\btransition down\b|^ down $/, 'FX', 'Going down'], [/\btransition up\b|^ up $|\brisers?\b/, 'FX', 'Going up'], [/\bimpacts?\b/, 'FX', 'Impacts'], [/\baccents?\b|\bear candy\b/, 'FX', 'Accents'], [/\bcombos?\b/, 'FX', 'Combos'], [/\bgunshots?\b|\bcars?\b/, 'FX', 'Guns and cars'], [/\bs?fx\b|\bsound effects?\b/, 'FX', 'Other effects'],
  [/\bmelod|\binst(rument(al)?)? loops?\b|\bone shots?\b/, 'Melody', 'Full melodies']
];
const LABS = WORDS.filter(w => w[0] === 'Drums').map(w => [w, new RegExp('^ (\\w+ ){0,2}?(' + w[2].source + ')')]);
const TYPEW = /\b(drums?|loops?|kicks?|snares?|claps?|rims?\w*|snaps?|(hi ?|open ?)?hats?|crash|ride|cymbals?|perc\w*|toms?|shakers?|808s?|bass\w*|melod\w*|vocals?|vox|midi|pads?|textures?|impacts?|risers?|downlifters?|accents?|combos?|sfx|fx|keys?|pianos?|bells?|choirs?|strings?|synths?|guitars?|organ|noise|saw|chords?|break|build|ambient|transition|phrases|scratch|misc|kit)\b/i;
const BPM = /(?:^|[^\d.])(\d{2,3}(?:\.\d+)?)\s*_?bpm/gi, KEYR = /(?:^|[\s_(\[\-])([A-G])(#| ?sharp|b| ?flat)?(?:(-?\d)|[\s_]*([Mm]aj(?:or)?|[Mm]in(?:or)?|m))?(?=$|[\s_)\]\-.])/;
const SURE = /(?:^|[\s_(\[\-.])([A-Ga-g])(#|b|[ -]?sharp|[ -]?flat)?([\s_]*)((?:(?:natural|harmonic|melodic|and)\s+)*)(min(?:or)?|maj(?:or)?|phrygian|dorian|aeolian|locrian|lydian|mixolydian)(?![a-z])/gi;
const temposIn = t => [...t.matchAll(BPM)].map(m => +m[1]).filter(b => b >= 50 && b <= 220);
const note = (l, a) => KEYS[(KEYS.indexOf(l.toUpperCase()) + (/#|sharp/i.test(a || '') ? 1 : a ? 11 : 0)) % 12];
// a key that is spelled out (Cmin, C sharp minor, G# harmonic minor), or else a plain letter where only a key can stand
function keyIn(t, isFile, hasBpm) {
  t = t.replace(/(bpm)(?=[A-G])/gi, '$1 ');
  for (const k of t.matchAll(SURE)) { if (/[a-g]/.test(k[1]) && !k[2] && k[3]) continue; return [note(k[1], k[2]), /^min|phryg|dor|aeol|locr/i.test(k[5])]; }
  const k = t.match(/[\[(]([A-G])(#|b)?(\d)?[\])]/) || t.match(KEYR); if (!k) return null;
  const sure = k[4] || k[3] || k[2] || isFile && /[\s\[(][A-G](#|b)?[\])]?\s*( (dry|wet)| copy)?\s*$/.test(t) || hasBpm && temposIn(t).length;
  if (!sure || k[1] === 'A' && !k[4] && !k[2] && !k[3] && !/[\[(]A[\])]|A\s*$|\bA \d/.test(t)) return null;
  return [note(k[1], k[2]), k[4] === 'm' || /^min/i.test(k[4] || '')];
}
const dirName = (n, pack) => { let t = n.replace(/^(clark audio\s*-\s*)+/i, '').replace(/_/g, ' ').trim(); const p = pack.replace(/ (collection|dnb|drum kit)$/i, '').toLowerCase(); let c = t.split(/\s+-\s+/); while (c.length > 1 && (c[0].toLowerCase().startsWith(p) || p.startsWith(c[0].toLowerCase()) || /^bonus$/i.test(c[0]))) c.shift(); t = c.join(' - '); if (t.toLowerCase().startsWith(p + ' ') && !/^\d|^kit/i.test(t.slice(p.length + 1))) t = t.slice(p.length + 1); return t || n; };
const bare = t => t.replace(/\(?\s*\b\d{2,3}(\.\d)?\s*_?bpm\b\s*/ig, ' ').replace(/\b\d{2,3}\s?bpm/ig, ' ');
// ---- Ghosthack writes its names in its own way: Ghosthack-TSFX2_Pulse Loop_110_Compulsion_F, GH_FS_Harp_ 1_80_Cmajor_Harp
// folder: what it holds, one sound or a loop, and the word that goes in front of the name when it isn't there
const GHOST = [
  [/song kits/, 'Track', 'Cinematic', 'loop'], [/loops \| celesta/, 'Melody', 'Bells and mallets', 'loop'], [/loops \| fx/, 'FX', 'Impacts', 'loop'], [/loops \| harp/, 'Melody', 'Harps', 'loop'], [/loops \| perc/, 'Drums', 'Percussion loops', 'loop'], [/loops \| piano/, 'Melody', 'Piano', 'loop'], [/loops \| strings/, 'Melody', 'Strings', 'loop'], [/loops \| synth/, 'Melody', 'Synths', 'loop'], [/loops \| woodw/, 'Melody', 'Flutes and brass', 'loop'],
  [/hits \| celesta/, 'Melody', 'Bells and mallets', 'one', 'Celesta'], [/hits \| guitar/, 'Guitar', 'Single chords', 'one', 'Guitar'], [/hits \| harp/, 'Melody', 'Harps', 'one', 'Harp'], [/hits \| horns/, 'Melody', 'Flutes and brass', 'one', 'Horns'], [/hits \| perc/, 'Drums', 'Percussion', 'one', 'Percussion FX'], [/hits \| piano/, 'Melody', 'Piano', 'one', 'Piano'], [/hits \| pizz/, 'Melody', 'Strings', 'one', 'Pizzicato'], [/hits \| strings/, 'Melody', 'Strings', 'one', 'Strings'], [/hits \| sub/, 'FX', 'Sub drops', 'one', 'Sub impact'],
  [/impact loops/, 'FX', 'Impact loops', 'loop', 'Impact loop'], [/pulse loops/, 'FX', 'Pulse loops', 'loop', 'Pulse loop'], [/sfx loops/, 'FX', 'Tension loops', 'loop', 'SFX loop'], [/ticking loops/, 'FX', 'Ticking loops', 'loop', 'Ticking loop'], [/bonus/, 'FX', 'Tension loops', 'loop'],
  [/braams/, 'FX', 'Braams', 'one', 'Braam'], [/drones/, 'Texture', 'Drones', 'one', 'Drone'], [/atmospheres/, 'Texture', 'Atmospheres', 'one', 'Atmosphere'], [/abstract/, 'FX', 'Abstract', 'one', 'Abstract'], [/basses/, 'Bass', 'Bass', 'one', 'Bass'], [/downshifters/, 'FX', 'Going down', 'one', 'Downshifter'], [/reverses/, 'FX', 'Reverses', 'one', 'Reverse'], [/sub booms/, 'FX', 'Sub drops', 'one', 'Sub boom'], [/subdrops/, 'FX', 'Sub drops', 'one', 'Sub drop'], [/synth sfx/, 'FX', 'Synth effects', 'one', 'Synth'], [/whooshes/, 'FX', 'Whooshes', 'one', 'Whoosh'], [/impacts/, 'FX', 'Impacts', 'one', 'Impact'], [/risers/, 'FX', 'Going up', 'one', 'Riser'],
  [/foley ambience \| metals/, 'Texture', 'Metal', 'one', 'Metal'], [/foley ambience \| smashed/, 'Texture', 'Smashed things', 'one', 'Smashed'], [/foley ambience \| forest/, 'Texture', 'Rain and nature', 'one', 'Forest'], [/foley ambience \| (processed|tension)/, 'Texture', 'Ambience', 'one', 'Tension'], [/foley/, 'Texture', 'Foley', 'one', 'Foley'], [/pads/, 'Texture', 'Pads', 'one', 'Pad'], [/synth/, 'Melody', 'Synths', 'one', 'Synth']
];
const TYPOS = [[/\bAbastact\b/i, 'Abstract'], [/\bGanular\b/i, 'Granular'], [/\bSounscape Rise ?/i, 'Soundscape rise '], [/\bRythm/gi, 'Rhythm'], [/\bErrie\b/, 'Eerie'], [/\bAtmopsherics\b/, 'Atmospherics'], [/\bMachiness\b/, 'Machines'], [/\bHumonoid\b/, 'Humanoid'], [/\bDarkeness\b/, 'Darkness'], [/\bImact\b/, 'Impact 3'], [/\bStacato\b/, 'staccato'], [/\bMonstrocity\b/, 'Monstrosity'], [/\bAlinesss\b/, 'Alienness'], [/\bTiK Tok\b/, 'Tik tok']];
// Names in Cinematic Orchestra that say another key than what plays. Every loop and chord in that pack was listened to,
// with two different key detectors; '' is where the real key isn't clear, so nothing is shown.
const HEARD = {
  'Piano 6': 'Bm', 'Piano 8': 'F#', 'Piano 9': '', 'Piano 11': 'A', 'Piano 12': 'D#', 'Piano 13': 'C#', 'Piano 14': 'A#', 'Piano 15': 'D#', 'Piano 16': 'D#',
  'Strings 3': 'Em', 'Strings 5': 'Am', 'Strings 7': 'Am', 'Strings 10': 'F#m', 'Strings 21': 'A#', 'Strings 26': 'F#', 'Strings 27': 'D', 'Strings 28': 'F#m', 'Strings 31': 'Cm', 'Strings 33 C#m': '', 'Strings 33 Cm': 'Am', 'Strings 33 Cm-1': 'Em', 'Strings 33 Cm-1-1': 'Em',
  'Synths 6': 'C#', 'Synths 11': 'Am', 'Synths 14': 'C', 'Synths 19': 'D#', 'Woodwinds & Metals 16': 'A#m', 'Woodwinds & Metals 17': 'G#m', 'Woodwinds & Metals 20': 'C#', 'Woodwinds & Metals 21': 'Cm', 'Song 2': 'D#', 'Song 5': 'G#m',
  'Guitar One Hits 25': 'C#maj7#11', 'Horns One Hits 1': 'D#m7/9', 'Horns One Hits 15': 'Fmaj', 'Strings One Hits 1': 'D#m7/9', 'Strings One Hits 8': 'D#maj', 'Strings One Hits 15': 'Fmaj', 'Pizzicato Strings One Hits 4': 'F#m7',
  'Harp One Hits 11': '', 'Harp One Hits 13': '', 'Harp One Hits 24': '', 'Harp One Hits 26': '', 'Harp One Hits 28': '', 'Harp One Hits 29': '', 'Harp One Hits 31': '', 'Harp One Hits 32': '', 'Harp One Hits 33': '', 'Harp One Hits 34': '', 'Harp One Hits 35': ''
};
const GKEY = /^(?:Key )?([A-G])(#|b)?(?: ?(maj(?:or)?|min(?:or)?|m+))?(?:-[A-G])?(?:\(\d\))?$/i, CHORD = /^([A-Ga-g])(#|b)?(ma?j?|min|(?=[5-7]))([\d#b]*)$/;
function ghost(seg, file, ext) {
  const dirs = seg.slice(1), up = dirs.join(' | ').toLowerCase(), rule = GHOST.find(g => g[0].test(up)) || GHOST.find(g => g[0].test(seg[0].toLowerCase())), full = file.replace(/\.[^.]+$/, ''); if (!rule || !/^(wav|aiff?|flac|ogg|mp3)$/.test(ext)) return null; let [, type, sub, sec, lead = ''] = rule;
  const pack = seg[0].replace(/^ghosthack\s*-?\s*/i, '').replace(/^Cinematic Essentials\s*-\s*/i, 'Cinematic ').replace(/\bVolume\b/i, 'Vol.') || 'Ghosthack', hits = /\bhits \|/.test(up), kit = type === 'Track';
  const bits = full.replace(/^#?(Ghosthack-(CE|TSFX\d*)|G[HS]_FS)_\s*/i, '').split('_').map(b => b.trim()).filter(Boolean); let bpm = 0, nr = '', key = '', minor = false, chord = '', words = [], said = '';
  bits.forEach((b, i) => {
    if (/^\d+$/.test(b)) { if (sec === 'loop' && +b >= 60 && +b <= 200 && (nr || i === 0 || !/^\d+$/.test(bits[i + 1] || ''))) bpm = +b; else nr = b; return; }
    const c = hits && i > 0 && b.match(CHORD); if (c) { if (!chord) { key = note(c[1], c[2]); minor = /^m(in)?$/.test(c[3]); } chord += (chord ? ' to ' : '') + note(c[1], c[2]) + c[3].replace(/^ma$/, 'maj') + c[4].replace(/^79/, '7/9').replace(/^911/, '9/11').replace(/^713/, '7/13').replace(/\/?b?9b$/, 'b9').replace(/7b$/, '7'); return; }
    if (/^Key Atonal$/i.test(b)) return; const k = (i > 0 || bits.length > 1) && b.match(GKEY); if (k && (k[3] || k[1] === k[1].toUpperCase())) { key = note(k[1], k[2]); minor = /^m(?!aj)/i.test(k[3] || ''); said = b; return; }
    words.push(b);
  });
  if (kit) { const n = dirs[dirs.length - 1].match(/\d+/), b = dirs[dirs.length - 1].match(/(\d{2,3})\s*bpm/i); nr = n ? String(+n[0]) : ''; if (b) bpm = +b[1]; if (!key) { const k = (dirs[dirs.length - 1].match(/([A-G])(#|b)?(maj|m)\w*\s*$/) || []); if (k[1]) { key = note(k[1], k[2]); minor = k[3] === 'm'; } } }
  if (sub === 'Going up' && /^(long|short)$/.test(up)) sub = cap(up) + ' risers';
  // what really plays
  const fam = kit ? 'Song' : words[0] || '', again = /(-1)+$/.exec(words[words.length - 1] || ''), where = fam + ' ' + nr, real = pack !== 'Cinematic Orchestra' ? undefined : [where + ' ' + said + (again ? again[0] : ''), where].map(k => HEARD[k]).find(x => x !== undefined);
  const set = t => { const m = t.match(/^([A-G])(#)?(m(?!aj))?/); key = m ? m[1] + (m[2] || '') : ''; minor = !!(m && m[3]); if (hits) chord = t; };
  if (real !== undefined) set(real); else if (pack === 'Cinematic Orchestra' && fam === 'Piano One Hits' && chord) set(KEYS[(KEYS.indexOf(key) + 11) % 12] + chord.replace(/^[A-G]#?/, ''));        // all ten play a semitone lower than they say
  // a clear name
  let last = words[words.length - 1] || '', name, song = '', part = false;
  if (kit) { song = 'Orchestra song ' + nr; part = !/^full track$/i.test(last); name = part ? cap(TYPOS.reduce((t, [a, b]) => t.replace(a, b), words[0]).toLowerCase().replace(/ ([b-d])$/, (m, x) => ' ' + (x.charCodeAt(0) - 96)).replace(/-1$/, ' 2').replace(/^fx$/, 'SFX')) : song; if (part) { sec = 'stem'; const w = flat(words[0]), f = WORDS.find(x => x[2].test(w) && x[0] !== 'Vocal'); [type, sub] = /^ sub/.test(w) ? ['Bass', 'Sub bass'] : /^ fx/.test(w) ? ['FX', 'Other effects'] : f ? [f[0], f[1]] : ['Melody', 'Strings']; } if (/^(Drums|FX)$/.test(type)) { key = ''; minor = false; } }
  else if (/^loops \|/.test(up) && !lead) { last = last.replace(/(-1)+$/, ''); if (sub === 'Impacts') sub = /builder/i.test(last) ? 'Going up' : /sweep/i.test(last) ? 'Sweeps and swells' : sub; name = cap(last.replace(/^Woodwinds & Metals?$/i, 'Woodwinds & metal').toLowerCase().replace(/^strings?$/, 'strings')) + ' ' + nr + (again ? ' (' + (again[0].length / 2 + 1) + ')' : ''); }
  else if (hits) name = lead + (/^(Drums|FX)$/.test(type) ? ' ' : ' chord ') + nr + (chord ? ' ' + chord : '');
  else {
    if (words.length > 1 && lead) words.shift(); name = TYPOS.reduce((t, [a, b]) => t.replace(a, b), words.join(' ') + (nr ? ' ' + nr : '')).replace(/\s*\((\d+)\)/g, ' $1').replace(/\s+/g, ' ').trim(); const w = flat(name);
    if (/bonus/.test(up)) { if (/\bperc\b|\bcymbal/.test(w)) [type, sub] = ['Drums', 'Percussion loops']; else if (/\bhits\b|\bimpacts\b/.test(w)) sub = 'Impact loops'; }
    if (/abstract sfx/.test(up)) { if (/^ whoosh/.test(w)) [sub, lead] = ['Whooshes', '']; else if (/^ sub boom/.test(w)) [sub, lead] = ['Sub drops', '']; else if (/^ going down/.test(w)) [sub, lead] = ['Going down', '']; else if (/\bsfx\b/.test(w)) lead = ''; }
    if (/\| synth$/.test(' | ' + up) && /\bplucks?\b/.test(w)) sub = 'Arps and plucks'; if (/\| tension$/.test(up)) { if (/\bimpact\b|\bhit\b|\bbell\b/.test(w)) [type, sub] = ['FX', 'Impacts']; else if (/\bstorm|\bwater\b|\brumble\b/.test(w)) sub = 'Rain and nature'; } if (/processed/.test(up)) lead = '';
    if (lead && !w.includes(' ' + lead.toLowerCase().split(' ')[0]) && !(lead === 'Riser' && /\bris(e|er|ing)\b/.test(w))) name = lead + ' ' + name; name = cap(name.replace(/^(Ambient )?Foley/, 'Foley').replace(/^Metals (\d)/, 'Metal $1').replace(/^(Atonal|Cluster) (Drone|Riser)/, (m, a, b) => a + ' ' + b.toLowerCase()).replace(/^Processed Ambience/, 'Processed ambience'));
  }
  return { seg, full: file, ext, bpms: bpm ? [bpm] : [], fit: false, sure: true, pack, dirs, bpm: sec === 'one' ? 0 : bpm, key, minor, wet: '', song, isPart: part, words: part ? name.toLowerCase() : '', base: name, nice: name, sec, type, sub, kit: false, path: [seg[0], pack, ...dirs, name] };
}
function sortFile(path) {
  { const seg = path.split('/'), file = seg.pop(), ext = (file.match(/\.([a-z0-9]+)$/i) || ['', ''])[1].toLowerCase(), at = seg.findIndex(d => /^ghosthack\s*-/i.test(d)), g = at >= 0 && ghost(seg.slice(at), file, ext); if (g) return g; }
  const seg = path.split('/'), file = seg.pop(), ext = (file.match(/\.([a-z0-9]+)$/i) || ['', ''])[1].toLowerCase(), pack = dirName(seg[0] || '', ''), dirs = seg.slice(1).map(d => dirName(d, pack)), F = dirs.map(flat);
  let base = file.replace(/\.[^.]+$/, '').replace(/^(clark audio\s*-\s*)+/i, '').replace(/_+/g, ' ').replace(/(chords|melody)(dry|wet)\b/i, '$1 $2').replace(/\s+/g, ' ').trim(); { const c = base.split(/\s+-\s+/), p = pack.toLowerCase(); const left = x => /[a-z]{2}/i.test(bare(x).replace(SURE, ' ')); while (c.length > 1 && left(c.slice(1).join(' - ')) && !TYPEW.test(c[0]) && (p.startsWith(c[0].toLowerCase()) || c[0].toLowerCase().startsWith(p) || /^(CA|EUPH|LFH|VB|LOFI)$/.test(c[0]))) c.shift(); base = c.join(' - '); const b = base.replace(/^(LFH|VB|RAGE|Rage|PRISM) /, ''); if (left(b)) base = b; } const all = base + ' ';
  // tempo and key, from the file or else the song folder
  const place = [all, ...dirs.slice().reverse()], bpms = [...new Set(place.flatMap(temposIn))]; let bpm = bpms[0] || 0, key = '', minor = false, keyAt = -1;
  if (!bpm && F.some(f => /\bloops?\b/.test(f)) && !/bpm/i.test(all)) { const b = all.match(/(?:^|[\s-])(\d{2,3})(?=[\s-])/); if (b && +b[1] >= 60 && +b[1] <= 200) bpms.push(bpm = +b[1]); }
  place.some((t, i) => { const k = keyIn(t, !i, bpm > 0); if (k) [key, minor, keyAt] = [k[0], k[1], i]; return !!k; });
  const wet = (/\bwet\b/i.exec(base) || F.some(f => /\bwet\b/.test(f))) ? 'wet' : (/\bdry\b/i.exec(base) && !/^(clap|kick|snare|hat|hi|piano|cy)/i.test(base) || F.some(f => /\bdry\b/.test(f))) ? 'dry' : '';
  // kit folder, song folder, one of its parts?
  const ki = F.findIndex(f => /^ (hazard dnb |late night ukg )?kit \d/.test(f)), ci = F.findIndex(f => /\bconstruction kits?\b/.test(f)); let si = -1; F.forEach((f, i) => { if (/^ (stems( midi)?|loops w stems) $/.test(f)) si = i; });
  const drywet = F.length && /^ (dry|wet) (stems|vocals) $/.test(F[F.length - 1]), part = ki >= 0 ? F.length > ki + 1 : drywet || si >= 0 && F.length > si + 1 || /\bstem \d\b|\bfull dry\b/i.test(base);
  let song = ki >= 0 ? dirs[ki] : drywet ? dirs[F.length - 2] : si >= 0 && dirs[si + 1] ? dirs[si + 1] : ci >= 0 && dirs[ci + 1] ? dirs[ci + 1] : '';
  const bonus = F.find(f => /\bpiano compositions?\b/.test(f)); if (bonus && dirs.length > 1) song = dirs[1];
  if (!song && F.some(f => /\b(loops|melod\w*)_loops|_by_ivan/.test(f))) song = '';
  if (!bpm && part && song) { const m = song.match(/[a-z]{3,} (\d{2,3})( [A-G](#|b)? ?(maj|min|m)\w*)?$/i); if (m && +m[1] >= 60 && +m[1] <= 200 && !/\b(loop|melody|melodic|drill|kit|beat|track|song|vol|tape)\s*\d+/i.test(song)) bpms.push(bpm = +m[1]); }
  const own = dirs.length && /^(drum )?loop \d/i.test(dirs[dirs.length - 1]) ? dirs[dirs.length - 1] : ''; if (own) song = own; else if (!song && dirs.length > 1 && /^(drum )?loop \d/i.test(dirs[dirs.length - 2])) song = dirs[dirs.length - 2];
  const isPart = part || !own && /^(drum )?loop \d/i.test(dirs[dirs.length - 2] || '');
  // the part's own words, without the song title in front or behind
  const songW = new Set(flat(bare(song)).trim().split(' ').filter(w => !TYPEW.test(w) || /^(dnb)$/.test(w)));
  const clean = flat(bare(base)).replace(/\b([a-g] ?(#|b|sharp|flat)?) (maj(or)?|min(or)?)\b/g, ' ').replace(/\b[a-g][#b]?(maj|min|m)\b/g, ' ').replace(/ [a-g]# $/, ' ').replace(/\s+/g, ' '); const sp = flat(bare(song).replace(/\b[A-G](#|b)? ?([Mm]aj|[Mm]in|m)\w*\b/g, ' ').replace(/ [A-G]\s*$/, ' ')), rest = isPart && sp.trim() ? clean.replace(sp, ' ') : clean; let words = isPart ? ' ' + (rest.trim() ? rest : clean).trim().split(' ').filter(w => !songW.has(w)).join(' ').replace(/^(drum loop|dnb drums|rnb (drums|melodies)|trap (drums|melodies)|vintage (drums|melodies)|(inst )?loop( \d+)?|drum loop \d+|kit \d+|hazard dnb kit \d (loops|stems|midi|drum one shots|serum preset))/g, '').trim().replace(/^drums? (?=\w)/, '').replace(/^.*\bdrum loop (?=\w)/, '') + ' ' : clean;
  if (isPart && ki >= 0) words = flat(base.split(/\s+-\s+/).pop()); if (isPart && words.trim() === '') words = clean;
  const first = t => { let best = null; WORDS.forEach(([c, s, r]) => { const m = r.exec(t); if (m && (!best || m.index < best[2] || m.index === best[2] && m[0].length > best[3])) best = [c, s, m.index, m[0].length]; }); return best; };
  const folder = () => { if (/ bass \| synth /.test(F.join('|'))) return ['Bass', 'Bass']; if (/\bbuild ups?\b/.test(F.join('|'))) return ['Drums', 'Build-ups']; for (let i = F.length - 1; i >= 0; i--) { const h = FOLD.find(x => x[0].test(F[i])); if (h) return [h[1], h[2]]; } const h = FOLD.find(x => x[0].test(flat(pack))); return h ? [h[1], h[2]] : null; };
  const up = F.join('|') + '|' + flat(pack); let sec, cat, sub;
  if (/^midi?$/.test(ext)) {
    sec = 'midi'; cat = 'MIDI'; const mood = [[/\bdark\b/, 'Dark'], [/\bdreamy\b/, 'Dreamy and romantic'], [/\benergetic\b/, 'Energetic'], [/\bnostalgic\b/, 'Nostalgic'], [/\boptimistic\b|\bupbeat\b/, 'Upbeat'], [/\bsad\b/, 'Sad and emotional'], [/^ lofi $|\blofi toolkit\b/, 'Lofi'], [/^ r b $/, 'R&B'], [/^ rap\b/, 'Rap and hip hop'], [/^ trap $/, 'Trap']], m = !song && [...F].reverse().concat(flat(pack)).map(f => mood.find(x => x[0].test(f))).find(Boolean), w = first(words);
    sub = m ? m[1] : isPart || song ? !w || flat(bare(base)).trim() === flat(bare(song)).trim() || /^ midi/.test(clean) ? /\bcinematic\b/.test(up) ? 'Full songs' : 'Full melodies' : w[0] === 'Drums' ? 'Drum patterns' : w[0] === 'Bass' ? 'Basslines' : /Chords|Pads/.test(w[1]) ? 'Chords' : 'Melody parts' : /\bchords?\b/.test(clean + up) && !/\btop melody\b|\bmelodies\b/.test(clean) ? 'Chords' : /\bbass\b/.test(clean + up) ? 'Basslines' : 'Full melodies';
  } else if (/preset|^fxp$|^vital$/.test(ext)) { sec = 'preset'; cat = 'Preset'; const w = first(words) || []; sub = w[0] === 'Bass' ? 'Bass' : w[0] === 'Texture' ? 'Pads and textures' : w[1] === 'Arps and plucks' ? w[1] : 'Leads and synths'; }
  else {
    const shots = isPart && F.some(f => /^ one ?shots? $/.test(f)), kitHits = ki >= 0 && /\bone shots?\b/.test(F[F.length - 1] || ''), kitLoops = ki >= 0 && /\bloops\b/.test(F[F.length - 1] || ''), hitDir = !isPart && /\b(one shots?|drum (kit|kits|hits)|\bkit)\b/.test(up) && !/\bloops?\b(?!.*\bshots?\b)/.test(F[F.length - 1] || '');
    sec = kitHits || shots ? 'one' : kitLoops ? 'loop' : isPart ? 'stem' : bpm && !hitDir ? 'loop' : /\b(loops?|grooves?|melod\w*|riffs?|build ups?|beds?|layers?|performances|tonal textures)\b/.test(up.replace(flat(pack), ' ')) && !hitDir ? 'loop' : 'one';
    // whole pieces of music
    if (ki >= 0 && !isPart) [cat, sub] = ['Track', 'Kit mixes']; else if (/\bexample mix\b/.test(clean)) [cat, sub] = ['Track', 'Example mixes']; else if (ci >= 0 && !isPart) [cat, sub] = ['Track', 'Band songs']; else if (bonus && /\bfull\b/.test(clean) || bonus && !/\bstem\b/.test(clean)) [cat, sub] = ['Track', 'Piano pieces']; else if (/\bcinematic compositions?\b/.test(up) && !isPart) [cat, sub] = ['Track', 'Cinematic'];
    else if (isPart) { const w = first(words); [cat, sub] = w || folder() || ['FX', 'Other effects']; if (!w && sub === 'Full loops' && !/^ ?(current|master) ?$/.test(words)) sub = 'Percussion'; if (sub === 'Full melodies' && /\bmelody\b/.test(words) && !/^ (current|master) /.test(words)) sub = 'Lead melodies'; if (bonus) [cat, sub] = ['Melody', 'Piano']; if (/\bdry (stems|vocals)|\bwet (stems|vocals)/.test(up) && /\bacapellas?\b/.test(up) && cat !== 'Vocal') [cat, sub] = ['Vocal', 'Vocal loops']; if (cat === 'Drums' && sub === 'Kicks' && /\bkick( snare| & snare)\b/.test(words)) sub = 'Full loops'; }
    else {
      const f = folder(), lab = LABS.map(([w, r]) => [w, r.exec(clean)]).filter(x => x[1]).sort((a, b) => (a[1][0].trim().split(' ').length - b[1][0].trim().split(' ').length))[0], w = first(clean);
      if (f && f[0] === 'Drums' && !/loops|Breaks|Build/.test(f[1])) { [cat, sub] = f; if (lab && lab[0][1] !== 'Full loops') sub = lab[0][1]; if (sub === 'Hi-hats' && /\bopen\b/.test(clean)) sub = 'Open hats'; }
      else if (f && f[0] === 'Drums') { [cat, sub] = f; if (sub === 'Full loops' && /\btops?\b/.test(clean)) sub = 'Top loops'; }
      else if (/\bdrum kits?\b|\bkit\b/.test(up) && !(f && /^(Bass|Vocal|FX)$/.test(f[0])) && w) [cat, sub] = w;
      else if (f && f[0] === 'Melody' && f[1] === 'Full melodies') { const inst = /\binstrument loops?\b|\bone shots?\b|\bone shot\b/.test(up) || /^ (piano|keys|electric piano|guitar|synth) /.test(clean); [cat, sub] = inst && w && !(w[0] === 'Drums' && !/\bcowbell/.test(clean)) ? w : f; if (/\bcowbell\b/.test(clean)) [cat, sub] = ['Melody', 'Bells and mallets']; if (sec === 'one' && sub === 'Full melodies') sub = 'Synths'; }
      else if (f && f[0] === 'FX') { [cat, sub] = f; const z = clean.replace(/\bs?fx\b/, ' '), x = WORDS.filter(y => y[0] === 'FX' && y[1] !== 'Other effects').find(y => y[2].test(z)); if (x && (sub === 'Other effects' || sub === 'Accents' && !/Impacts|Accents/.test(x[1]))) sub = x[1]; else if (sub === 'Accents' && /\btires?\b/.test(z)) sub = 'Guns and cars'; else if (sub === 'Accents') { const w2 = WORDS.find(y => /^(Sweeps and swells|Whooshes|Reverses)$/.test(y[1]) && y[2].test(z)); if (w2) sub = w2[1]; } if (sub === 'Other effects' && w && w[0] === 'Drums' && /^ (drift )?(sfx )?perc/.test(clean)) [cat, sub] = ['Drums', 'Percussion']; if (/\bdrift\b/.test(clean) && /\bperc\b/.test(clean)) [cat, sub] = ['Drums', 'Percussion']; if (/^ texture/.test(clean)) [cat, sub] = ['Texture', 'Ambience']; }
      else if (f) { [cat, sub] = f; } else [cat, sub] = w || (sec === 'loop' ? ['Melody', 'Full melodies'] : ['Other', 'Other']);
      if (/^(amp feedback|guitar (harmonics|muting|scrape)|pick slide|record stop|reverse strum|string pluck|tone build)/i.test(base)) [cat, sub] = ['Guitar', 'Noises and slides'];
      if (/\bpalm mutes?\b/.test(clean)) [cat, sub] = ['Guitar', 'Palm mutes']; if (/\bbreakdown\b/.test(clean) && /breakdowns/.test(up)) [cat, sub] = ['Guitar', 'Breakdowns']; if (cat === 'Guitar' && sec === 'one' && sub !== 'Noises and slides') sub = 'Single notes';
      if (cat === 'Bass' && /\belectric guitar\b/.test(clean)) [cat, sub] = ['Guitar', 'Single notes']; if (cat === 'Bass' && sub === 'Bass' && /\bbass guitar\b|\bupright\b/.test(clean)) sub = 'Acoustic bass';
      if (cat === 'Vocal') { if (/\bchoir\b|\bchant\b/.test(clean)) sub = 'Choirs'; else if (/\bharmony\b/.test(clean)) sub = 'Harmonies and ad-libs'; else if (/\blead vocal\b/.test(clean)) sub = 'Lead vocals'; else if (/\bacapellas?\b/.test(clean)) { sub = 'Acapellas'; sec = 'loop'; } else if (sec === 'one') sub = 'Phrases and shouts'; }
      if (cat === 'Texture' && sub === 'Ambience') sub = /\bvinyl\b|\btapes?\b|\brecord\b|\bcassette\b|\bcrackle\b|\bstatic\b|\bvhs\b/.test(clean) ? 'Vinyl and tape' : /\brain\w*\b|\bthunder\b|\bnature\b|\bwater\b|\briver\b|\bwind\b|\bbackyard\b|\bjapan\b|\bwell\b/.test(clean) ? 'Rain and nature' : sub;
      if (sub === 'Other effects' && /\bflash\b|\bclanka\b|\bdata\b|\bbytes\b/.test(clean)) sub = 'Glitches and zaps';
    }
  }
  if (cat === 'FX' && sub === 'Other effects') { const z = (isPart ? words : clean).replace(/\bs?fx\b/g, ' '), x = WORDS.find(y => y[0] === 'FX' && y[1] !== 'Other effects' && y[1] !== 'Accents' && y[2].test(z)); if (x) sub = x[1]; }
  if (cat === 'Track') sec = 'loop'; if (sec === 'stem' && /^(Harmon|Lead v)/.test(sub) && !isPart) sec = 'loop';
  // a single hit has no tempo of its own, and drums only have a key when their own name says so
  if (sec === 'one' && !temposIn(all).length) bpm = 0; if (/^(Drums|FX)$/.test(cat) && keyAt > 0) { key = ''; minor = false; }
  return { seg, full: file, ext, bpms, fit: false, pack: pack || 'Dropped files', dirs, bpm, key, minor, wet, song, isPart, words: words.trim(), base, sec, type: cat, sub, kit: ki >= 0, path: [pack || 'Dropped files', ...dirs] };
}

// ---- clear names, and which sounds belong together (same kit, same song, dry and wet)
const NICE = [[/\b(hi ?hats|hats)\b/, 'hi-hats'], [/\b(hi ?hat|(?<!open |closed )hat)(?=\b|\d)/, 'hi-hat'], [/\bopenhat/, 'open hat'], [/\bperc\b/, 'percussion'], [/\btamb\b/, 'tambourine'], [/\bs?fx\b/, 'SFX'], [/\bfm\b/, 'FM'], [/\buk\b/, 'UK'], [/\bep\b/, 'EP'], [/\bvox\b/, 'vocal'], [/\bsytnh\b/, 'synth'], [/\b(guitar) l\b/, '$1 left'], [/\b(guitar) r\b/, '$1 right'], [/ midi$/, '']];
const cap = t => t ? t[0].toUpperCase() + t.slice(1) : t;
const songName = t => { const n = songRaw(t).replace(/\bfull\b/i, '').trim(); return /^(drum )?(loop )?\d+$/i.test(n) ? 'Loop ' + +n.match(/\d+/)[0] : n; };
const songRaw = t => cap(bare(t.replace(/^(clark audio\s*-\s*)+/i, '')).replace(/[\s(_-]+[A-G](#|b)?[\s_]*([Mm]aj(or)?|[Mm]in(or)?|m)(?=$|[\s_)-])/g, ' ').replace(/\(\s*\)?/g, ' ').replace(/( [A-G](#|b)?)+\s*$/, '').replace(/\b(full drum loop|drum loops?|percussion loop|DnB Drums|(RnB|Trap|Vintage) (Drums|Melodies)|Melody Loop|Melodic)\b/gi, ' ').replace(/\s+-\s+|_+|[()\[\]]/g, ' ').replace(/\s+/g, ' ').replace(/^[\s-]+|[\s-]+$/g, '').trim());
const soundName = r => { let t = bare(' ' + r.base + ' '); if (r.key) t = t.replace(/[\s(\[_-]+[A-G](#|b| Sharp| Flat)?-?\d?([\s_]*([Mm]aj(or)?|[Mm]in(or)?|m))?[)\]]?(?=\s*($|dry|wet|guitar|chords|melody|rhythm|copy|midi\s*$|\(|- ))/i, ' '); return cap(t.replace(/\s+-\s+|-\s+|\s+-/g, ' ').replace(/[()\[\]]/g, ' ').replace(/\bHi-?hat\b/gi, 'Hi-hat').replace(/\s+/g, ' ').replace(/\b(808|bell) \1\b/i, '$1').trim()) || r.base; };
const songKey = (n, bpm) => { const w = flat(n).trim().split(' ').filter(x => !/^(drums?|loops?|full|tops?|inst|instrumental|dry|wet|heavy|light|riff|current|master)$/.test(x)).map(x => /^\d+$/.test(x) ? +x : x); return w.every(x => typeof x === 'number' || x === 'drill') ? w.join('') + '@' + bpm : w.join(''); };
function together(list) {
  const G = {}, add = (id, s, name, what) => { (G[id] = G[id] || { id, name, what, pack: s.pack, ids: [] }).ids.push(s); };
  list.forEach(s => {
    s.gid = '';
    if (s.isPart) { const w = NICE.reduce((t, [a, b]) => t.replace(a, b), s.words), p = s.nice || cap(s.sec === 'midi' ? w.replace(/\bmidi\b/, ' ').replace(/\s+/g, ' ').trim() : w); s.song = songName(s.song) || s.song; if (s.bpm && s.song.endsWith(' ' + s.bpm)) s.song = s.song.slice(0, -String(s.bpm).length - 1); const same = !p && s.sec === 'midi' || flat(p).trim() === flat(s.song).trim(); s.short = same ? s.sec === 'midi' ? 'MIDI' : 'Full' : p || s.base; s.name = s.short; s.title = s.song + (same ? s.sec === 'midi' ? '' : ' full' : ' ' + p); }
    else if (s.nice) s.name = s.short = s.title = s.nice;
    else { s.name = soundName(s); if (s.sec === 'midi') s.name = cap(s.name.replace(/^(NOS|DR|EM|SAD|UP|Dark) MIDI\b/i, s.sub.split(' ')[0]).replace(/\bMIDI\b/i, ' ').replace(/^(\w+ \d+)\. /, '$1 ').replace(/\s+/g, ' ').trim()) || s.name; if (s.wet && !/\b(dry|wet)\b/i.test(s.name)) s.name += ' ' + s.wet; s.short = s.title = s.name; if (s.sec !== 'one') s.song = s.kit ? s.song : songName(s.base.replace(/^Bass (?=[A-Z])(?!Guitar)/, '').replace(/\b(tops|chords|melody|rhythm( \d+)?|dry|wet|(\(?(dry|wet)\s+acapella\)?))\s*$/i, '').replace(/ Guitar (L|R|Clean|Lead)( \d+)?$/i, '')); }
    if (s.kit) { const k = s.dirs.find(d => /^(.*- )?kit \d/i.test(d)), n = (k.match(/kit \d+/i) || [k])[0]; s.song = cap(n); add(s.pack + '/' + n, s, s.pack.replace(/ dnb$/i, '') + ' ' + n.toLowerCase(), 'Kit'); }
    else if (s.sec === 'one' && s.type === 'Drums') { const d = s.dirs.filter(x => /\bkit\b|sampler drums|processed drums|drum hits/i.test(x)), n = d.length && !/^(drum kit|drum hits|drum kits)$/i.test(d[d.length - 1]) ? d[d.length - 1] : ''; add(s.pack + '/drums/' + n, s, !n ? s.pack.replace(/ (collection|drum kit|sample collection)$/i, '') + ' drum kit' : n === n.toUpperCase() ? cap(n.toLowerCase()) : n.replace(/ (Drum )?Kit$/, m => m.toLowerCase()), 'Drum kit'); }
    else if (s.song) add(s.pack + '/song/' + songKey(s.song, s.bpm), s, s.song, 'Song');
    else if (s.sec === 'one' && s.wet) add(s.pack + '/pair/' + s.name.replace(/ (dry|wet)$/i, '') + s.key, s, s.name.replace(/ (dry|wet)$/i, ''), 'Pair');
  });
  Object.values(G).forEach(g => { if (g.ids.length < 2) { delete G[g.id]; return; } if (g.what !== 'Drum kit') { const n = {}; g.ids.forEach(s => { if (s.fit && s.bpm) n[s.bpm] = (n[s.bpm] || 0) + 1; }); const b = +Object.keys(n).sort((x, y) => n[y] - n[x])[0]; if (b) g.ids.forEach(s => { if (!s.fit && s.sec !== 'one' && s.type !== 'Track') s.bpm = b; }); } if (g.what === 'Song' && g.ids.length === 2 && g.ids.every(s => s.wet)) g.what = 'Pair'; g.bpm = g.what === 'Drum kit' ? 0 : (g.ids.find(s => s.bpm) || {}).bpm || 0; const k = g.what !== 'Drum kit' && g.ids.find(s => s.key) || {}; g.key = k.key || ''; g.minor = k.minor; g.ids.forEach(s => { s.gid = g.id; }); });
  return G;
}

// ---- the real length of a loop settles its tempo: a loop is a whole number of bars
const barsOff = (len, bpm, step) => { const q = len * bpm / 240, k = Math.round(q / step) * step; return k < .5 ? 9 : Math.abs(q - k) * 240 / bpm; };
function settle(s, len) {
  if (!len || s.sec === 'one' || s.type === 'Track' || s.sec === 'midi' || s.sec === 'preset') return;
  let b = s.bpms.find(x => barsOff(len, x, .5) < .008); if (s.sure) { s.fit = !!b; return; }
  // the label is a little off: the nearest whole tempo that gives an even number of bars, to the millisecond
  for (let d = 1; !b && d <= 8; d++) for (const n of s.bpms) for (const x of [Math.round(n) + d, Math.round(n) - d]) if (!b && (barsOff(len, x, 2) < .0005 || [1, 2, 4, 8, 16].some(k => Math.abs(240 * k / x - len) < .0016))) b = x;
  // no usable label at all
  if (!b && /^(Drums|Bass|Melody|Guitar)$/.test(s.type)) for (const k of [4, 8, 2, 16]) { const x = Math.round(240 * k / len); if (!b && x >= 70 && x < 140 && Math.abs(240 * k / x - len) < .0005) b = x; }
  if (b) { s.bpm = b; s.fit = true; }
}
const packName = p => p.replace(/ (sample )?collection$/i, '').replace(/\bdnb\b/i, 'DnB').replace(/\b[A-Z]{4,}\b/g, w => /^MIDI$/.test(w) ? w : w[0] + w.slice(1).toLowerCase());
const TILES = [
  ['Fav', 'Favourites', []],
  ['Drums', 'Drums', [['Kicks', 'Drums', 'Kicks'], ['Snares', 'Drums', 'Snares'], ['Claps', 'Drums', 'Claps', 'Rims and snaps'], ['Hats', 'Drums', 'Hi-hats', 'Open hats', 'Shakers'], ['Cymbals', 'Drums', 'Cymbals'], ['Percussion', 'Drums', 'Percussion'], ['Fills', 'Drums', 'Fills and rolls', 'Build-ups'], ['Loops', 'Drums', 'Full loops', 'Breaks', 'Top loops', 'Percussion loops']]],
  ['Bass', 'Bass', [['808s', 'Bass', '808s'], ['Bass', 'Bass', 'Bass', 'Sub bass', 'Acoustic bass'], ['Growls', 'Bass', 'Growls and reeses']]],
  ['Melody', 'Melodies', [['Full melodies', 'Melody', 'Full melodies', 'Lead melodies'], ['Piano', 'Melody', 'Piano', 'Keys and Rhodes'], ['Bells', 'Melody', 'Bells and mallets'], ['Strings', 'Melody', 'Strings', 'Harps'], ['Flutes & brass', 'Melody', 'Flutes and brass'], ['Synths', 'Melody', 'Synths'], ['Plucks', 'Melody', 'Arps and plucks'], ['Chords', 'Melody', 'Chords'], ['Asian', 'Melody', 'Asian instruments']]],
  ['Guitar', 'Guitars', [['Heavy', 'Guitar', 'Heavy riffs', 'Palm mutes', 'Breakdowns'], ['Light', 'Guitar', 'Light riffs', 'Clean', 'Acoustic'], ['Leads', 'Guitar', 'Lead'], ['Grooves', 'Guitar', 'Grooves', 'Rhythm'], ['Single notes', 'Guitar', 'Single notes', 'Single chords'], ['Noises', 'Guitar', 'Noises and slides'], ['Other', 'Guitar', 'Other guitar']]],
  ['Vocal', 'Vocals', [['Singing', 'Vocal', 'Acapellas', 'Lead vocals', 'Harmonies and ad-libs'], ['Loops', 'Vocal', 'Vocal loops'], ['Shouts', 'Vocal', 'Phrases and shouts'], ['Choirs', 'Vocal', 'Choirs']]],
  ['Texture', 'Pads & drones', [['Pads', 'Texture', 'Pads'], ['Drones', 'Texture', 'Drones'], ['Atmospheres', 'Texture', 'Atmospheres', 'Ambience'], ['Textures', 'Texture', 'Tonal textures', 'Rhythmic textures', 'Granular'], ['Nature', 'Texture', 'Rain and nature'], ['Foley', 'Texture', 'Foley', 'Metal', 'Smashed things'], ['Vinyl', 'Texture', 'Vinyl and tape']]],
  ['FX', 'Effects', [['Going up', 'FX', 'Going up', 'Long risers', 'Short risers'], ['Going down', 'FX', 'Going down', 'Sub drops'], ['Sweeps', 'FX', 'Sweeps and swells', 'Whooshes', 'Reverses'], ['Impacts', 'FX', 'Impacts'], ['Braams', 'FX', 'Braams'], ['Loops', 'FX', 'Ticking loops', 'Pulse loops', 'Impact loops', 'Tension loops'], ['Accents', 'FX', 'Accents', 'Combos'], ['Glitches', 'FX', 'Glitches and zaps', 'Scratches and stops'], ['Abstract', 'FX', 'Abstract', 'Synth effects'], ['Other', 'FX', 'Guns and cars', 'Other effects']]],
  ['MIDI', 'MIDI', [['Melodies', 'MIDI', 'Full melodies', 'Melody parts'], ['Chords', 'MIDI', 'Chords'], ['Bass', 'MIDI', 'Basslines'], ['Drums', 'MIDI', 'Drum patterns'], ['Songs', 'MIDI', 'Full songs'], ['Moods', 'MIDI', 'Dark', 'Dreamy and romantic', 'Energetic', 'Nostalgic', 'Upbeat', 'Sad and emotional'], ['Styles', 'MIDI', 'Lofi', 'R&B', 'Rap and hip hop', 'Trap']]],
  ['More', 'More', [['Full tracks', 'Track', 'Kit mixes', 'Band songs', 'Cinematic', 'Piano pieces', 'Example mixes'], ['Serum presets', 'Preset', 'Bass', 'Leads and synths', 'Pads and textures', 'Arps and plucks'], ['Other', 'Other', 'Other']]]
];
const TNAME = Object.fromEntries(TILES.map(t => [t[0], t[1]])), SPOT = {};
TILES.forEach(([id, , pills], i) => pills.forEach(([name, type, ...subs], j) => subs.forEach((s, k) => { SPOT[type + '|' + s] = [id, name, i * 1000 + j * 20 + k]; })));
const KIND = /^(\d+[ ._-]*)?(one.?shots?|loops?|stems?|midi|drums?|kicks?|snares?|claps?|hats?|percs?|percussion|808s?|bass|melod|fx|effects?|vocals?|vox|pads?|textures?|ambien|wavs?|audio|samples?|presets?|construction|guitars?|synths?|chords?|24.?bit)/i;

// ---- what the plugin calls
const pad = t => t.toLowerCase().replace(/\d+/g, n => n.padStart(4, '0')), r2 = n => Math.round(n * 100) / 100;
let LIST = [];
// a folder full of packs becomes one pack each; a single pack stays whole
function begin(text) {
  const all = text ? text.split('\n') : [], seg = all.map(p => p.split('/')), kids = new Set(seg.filter(p => p.length > 2).map(p => p[1])), maker = /^(clark audio|ghosthack)\s*-\s*\S/i.test((seg[0] || [''])[0].trim()), plain = /^(my )?(new )?(ghosthack|clark audio|samples?|sounds?|sample ?packs?|packs?|kits|library|libraries|splice|music|downloads|desktop|audio)( folder)?$/i.test((seg[0] || [''])[0].trim()), bundle = !maker && (kids.size > 1 || plain) && [...kids].filter(k => KIND.test(k)).length < kids.size / 2 && (plain || seg.filter(p => p.length > 2).length > all.length * .8);
  return all.map(p => { const s = p.split('/'); return bundle && s.length > 2 ? s.slice(1).join('/') : s.length > 1 ? p : 'Dropped files/' + p; }).join('\n');
}
function reset() { LIST = []; return 0; }
function add(text) { text.split('\n').forEach(p => { const s = sortFile(p); s.id = p; LIST.push(s); }); return LIST.length; }
// one line per sound: length in seconds, then the tempo written inside a MIDI file
function finish(text) {
  const lens = text.split('\n').map(x => x.split(' ').map(Number)); LIST.forEach((s, i) => { const [len, own] = lens[i] || [0, 0]; if (s.sec === 'midi') { if (!s.bpm && own && own !== 120) s.bpm = r2(own); } else settle(s, len); });
  const G = together(LIST), rank = s => s.type === 'Track' ? -1 : !s.isPart && s.sec === 'loop' ? (s.tuck ? .5 : 0) : { loop: 1, stem: 2, one: 3, midi: 4, preset: 5 }[s.sec], gs = Object.values(G), at = {};
  LIST.forEach(s => { s.tuck = false; s.parts = 0; [s.tile, s.pill, s.ord] = SPOT[s.type + '|' + s.sub] || ['More', 'Other', 9e3]; s.sk = pad(s.title); });
  // stems and dry copies live with their loop: the loop is listed, the rest shows in its set
  gs.forEach(g => { if (g.what === 'Drum kit') return; const main = g.ids.filter(s => !s.isPart && s.sec === 'loop'); g.ids.forEach(s => { s.tuck = main.length > 0 && s.isPart && (s.sec === 'stem' || s.sec === 'loop') || s.wet === 'dry' && s.sec === 'loop' && main.some(m => m !== s && m.wet === 'wet' && m.sub === s.sub); }); const lead = main.filter(s => !s.tuck); lead.forEach(s => { s.parts = g.ids.length - lead.length; }); });
  LIST.forEach((s, i) => { s.i = i; s.form = s.tuck || s.sec === 'stem' ? 'stem' : s.sec; });
  const short = (s, g) => { if (g.what === 'Drum kit') return s.name; if (g.what === 'Pair' && s.wet) return s.wet === 'dry' ? 'Dry' : 'Wet'; let t = s.name; if (t.toLowerCase().startsWith(g.name.toLowerCase() + ' ')) t = t.slice(g.name.length + 1); return cap(t); };
  gs.forEach((g, n) => { at[g.id] = n; g.ids.sort((a, b) => g.what === 'Drum kit' && a.ord - b.ord || rank(a) - rank(b) || (a.sk < b.sk ? -1 : 1)); g.ids.forEach(s => { s.sn = short(s, g); }); });
  const twin = s => { const g = G[s.gid], a = g ? g.ids.filter(x => x.sec === 'loop' || x.sec === 'stem') : [], t = a.find(x => x.words === s.words) || a.find(x => x.words && (x.words.includes(s.words) || s.words.includes(x.words))); return t ? t.i : -1; };
  const hay = s => (' ' + [s.full, s.path.join('/'), CATS[s.type][0], s.sub, s.key + (s.minor && s.key ? 'm' : ''), s.key, s.bpm || '', s.pill === 'Kicks' ? 'bassdrum' : s.pill === 'Hats' ? 'hihat' : ''].join(' ')).toLowerCase().replace(/[\/_(\[-]+/g, ' ');
  return JSON.stringify({
    s: LIST.map(s => [s.pack, s.type, s.sub, s.tile, s.pill, s.ord, s.sec, s.form, r2(s.bpm), s.key, s.minor ? 1 : 0, s.wet, s.isPart ? s.title : s.name, s.title, s.sn || s.name, s.sk, s.gid ? at[s.gid] : -1, s.isPart ? 1 : 0, s.tuck ? 1 : 0, s.parts, s.fit ? 1 : 0, s.sec === 'preset' ? twin(s) : -1, hay(s)]),
    g: gs.map(g => [g.id, g.name.replace(/\b[A-Z]{4,}\b/g, x => packName(x)), g.what, g.pack, pad(g.name), g.ids.map(s => s.i)]),
    p: [...new Set(LIST.map(s => s.pack))].map(p => [p, packName(p)])
  });
}
const tiles = () => JSON.stringify(TILES.map(([id, name, pills]) => [id, name, pills.map(p => p[0])]));
