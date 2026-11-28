"""Prepare the pinned Duktape amalgamation and the offline iCalendar reader."""
from pathlib import Path
import hashlib, json, tarfile, urllib.request
root=Path(__file__).resolve().parents[1]
out=root/'build/ical';out.mkdir(exist_ok=True,parents=True)
archive=out/'duktape-2.7.0.tar.xz'
if not archive.exists():
    urllib.request.urlretrieve('https://github.com/svaarala/duktape/releases/download/v2.7.0/duktape-2.7.0.tar.xz',archive)
if hashlib.sha256(archive.read_bytes()).hexdigest()!='90f8d2fa8b5567c6899830ddef2c03f3c27960b11aca222fa17aa7ac613c2890':raise ValueError('Duktape source checksum')
with tarfile.open(archive) as t:
    for name in ('duktape.c','duktape.h','duk_config.h'):
        (out/name).write_bytes(t.extractfile('duktape-2.7.0/src/'+name).read())
cfg=out/'duk_config.h'
cfg.write_text(cfg.read_text(encoding='utf-8').replace('#undef DUK_USE_INTERRUPT_COUNTER','#define DUK_USE_INTERRUPT_COUNTER').replace('#undef DUK_USE_EXEC_TIMEOUT_CHECK','extern int roozpod_feed_timeout(void *);\n#define DUK_USE_EXEC_TIMEOUT_CHECK(x) roozpod_feed_timeout(x)'))
js=(root/'assets/ical/ical.min.js').read_text(encoding='utf-8')+'\nvar TZDATA='+ (root/'assets/ical/zones.json').read_text(encoding='utf-8')+';\n'+(root/'src/subscription.js').read_text(encoding='utf-8')
(out/'program.h').write_text('static const char program[]=\n'+'\n'.join(json.dumps(js[i:i+1000],ensure_ascii=True) for i in range(0,len(js),1000))+';\n')
