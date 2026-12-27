/* The today card's sky: a live sky drawn with WebGL behind the card's text. Its colours follow
   the Sun's real altitude in your city, its clouds and weather follow the forecast, and at night
   it shows stars and the Moon in tonight's phase. One canvas is kept and moved into the card each
   time the sidebar is drawn again. It runs at about 30 frames a second only while it can be seen,
   and stands still with reduced motion. */
'use strict';

const SKY_SHADER = `
precision highp float;
uniform vec2 res; uniform float t,sunAlt,sunAz,cover,rain,snow,storm,moonPhase,moonOn; uniform vec2 moonUv;
// Cloud noise and layering follow "2D Clouds" by drift (shadertoy.com/view/4tdSWr),
// whose author allows any use.
const mat2 M=mat2(1.6,1.2,-1.2,1.6);
vec2 h2(vec2 p){p=vec2(dot(p,vec2(127.1,311.7)),dot(p,vec2(269.5,183.3)));return -1.+2.*fract(sin(p)*43758.5453123);}
float sn(vec2 p){const float K1=.366025404,K2=.211324865;vec2 i=floor(p+(p.x+p.y)*K1);vec2 a=p-i+(i.x+i.y)*K2;
 vec2 o=(a.x>a.y)?vec2(1,0):vec2(0,1);vec2 b=a-o+K2,c=a-1.+2.*K2;vec3 h=max(.5-vec3(dot(a,a),dot(b,b),dot(c,c)),0.);
 vec3 n=h*h*h*h*vec3(dot(a,h2(i)),dot(b,h2(i+o)),dot(c,h2(i+1.)));return dot(n,vec3(70.));}
float hash(vec2 p){p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
float hash1(float n){return fract(sin(n)*43758.5453);}
vec3 dirOf(float el,float az){return vec3(sin(az)*cos(el),sin(el),-cos(az)*cos(el));}
void main(){vec2 uv=gl_FragCoord.xy/res;float asp=res.x/res.y;
 float elv=(uv.y-.3)*1.3;
 // the sun is drawn no higher than the empty band in the middle of the card (never behind the
 // words at the top); the colours still follow its real height
 float shown=sunAlt>0.?.38*(1.-exp(-sunAlt*2.5)):sunAlt;
 vec3 d=dirOf(elv,(uv.x-.5)*1.15),s=dirOf(shown,sunAz);
 float el=max(d.y,0.);
 float night=smoothstep(.02,-.25,sunAlt),day=smoothstep(-.14,.06,sunAlt);
 vec3 Z[7],H[7];float A[7];
 A[0]=-.6;Z[0]=vec3(.02,.035,.09);H[0]=vec3(.07,.11,.23);
 A[1]=-.22;Z[1]=vec3(.04,.07,.18);H[1]=vec3(.2,.2,.42);
 A[2]=-.1;Z[2]=vec3(.12,.16,.38);H[2]=vec3(.78,.47,.55);
 A[3]=0.;Z[3]=vec3(.22,.35,.62);H[3]=vec3(1.,.58,.36);
 A[4]=.1;Z[4]=vec3(.25,.47,.78);H[4]=vec3(1.,.78,.58);
 A[5]=.3;Z[5]=vec3(.16,.44,.85);H[5]=vec3(.62,.82,.97);
 A[6]=.8;Z[6]=vec3(.1,.38,.84);H[6]=vec3(.55,.78,.96);
 vec3 zc=Z[0],hc=H[0];
 for(int i=0;i<6;i++){float f=clamp((sunAlt-A[i])/(A[i+1]-A[i]),0.,1.);if(sunAlt>A[i]){zc=mix(Z[i],Z[i+1],f);hc=mix(H[i],H[i+1],f);}}
 vec3 col=mix(hc,zc,pow(smoothstep(0.,.9,el),.6));
 // an overcast sky is a flat grey-blue, not a bright blue
 float oc=smoothstep(.55,1.,cover);
 vec3 ocSky=mix(mix(vec3(.6,.64,.71),vec3(.43,.48,.57),el*1.2)*mix(.35,1.,day),vec3(.05,.06,.09),night);
 col=mix(col,ocSky,oc*.85);
 float sd0=max(dot(d,s),0.);
 vec3 gC=mix(vec3(1.,.5,.25),vec3(1.,.95,.85),smoothstep(0.,.35,sunAlt))*smoothstep(-.2,.0,sunAlt)*(1.-oc*.8);
 col+=gC*(pow(sd0,6.)*.35+pow(sd0,60.)*.45)*(1.-smoothstep(0.,.5,el)*.3);
 col+=gC*.25*exp(-el*14.)*smoothstep(.5,1.,1.-abs(d.x-s.x));
 if(d.y<0.)col=mix(col,hc*.75,smoothstep(0.,-.15,d.y)*.6);
 // stars
 vec2 sc=uv*vec2(70.*asp,70.);vec2 ce=floor(sc);float h=hash(ce);
 vec2 sp=vec2(hash(ce+.31),hash(ce+.73));float sd=length(fract(sc)-sp);
 float tw=.55+.45*sin(t*(1.5+h*3.)+h*60.);
 float star=step(.965,h)*smoothstep(.09,0.,sd)*tw*night*smoothstep(.0,.25,el);
 // clouds on a plane above the viewer
 float ca=0.,cl=1.;
 if(d.y>-.02){vec2 p=vec2(d.x,-d.z)/(max(d.y,0.)+.16)*.55;float tm=t*.025;
  float q=0.,am=.1;vec2 n=p*.55;for(int i=0;i<6;i++){q+=sn(n)*am;n=M*n;am*=.4;}
  float r=0.,w=.8;vec2 u=p*1.1-q+tm;for(int i=0;i<6;i++){r+=abs(w*sn(u));u=M*u+tm;w*=.7;}
  float f=0.;w=.7;u=p*1.1-q+tm;for(int i=0;i<6;i++){f+=w*sn(u);u=M*u+tm;w*=.6;}
  f*=r+f;
  float c=0.;w=.4;u=p*2.2-q+tm*2.;for(int i=0;i<5;i++){c+=w*sn(u);u=M*u+tm*2.;w*=.6;}
  float c1=0.;w=.4;u=p*3.3-q+tm*3.;for(int i=0;i<5;i++){c1+=abs(w*sn(u));u=M*u+tm*3.;w*=.6;}
  c+=c1;
  float cov=mix(-.45,.85,cover);
  ca=clamp(cov+8.*f*r+c,0.,1.)*smoothstep(-.02,.12,d.y);
  cl=clamp(.5+.35*c,0.,1.);}
 vec3 sunT=mix(vec3(1.,.45,.2),vec3(1.,.96,.9),smoothstep(.0,.4,sunAlt))*day;
 vec3 amb=mix(vec3(.05,.065,.1),mix(vec3(.42,.46,.55),vec3(.62,.67,.76),day),day);
 vec3 lit=mix(sunT*.95+amb*.35,amb*1.15,oc*.7);
 vec3 dark=amb*mix(.6,.48,oc);
 float twi=smoothstep(-.22,-.04,sunAlt)*(1.-smoothstep(.06,.3,sunAlt))*(1.-oc);
 lit=mix(lit,hc*1.08+vec3(.05),twi*.75);dark=mix(dark,mix(zc,hc,.45)*.95,twi*.7);
 vec3 cc=mix(dark,lit,cl);
 cc+=sunT*pow(sd0,8.)*.55*(1.-oc*.7);
 cc*=mix(1.,.55,clamp(rain*.7+storm*.5,0.,1.));
 if(moonOn>.5)cc+=vec3(.05,.06,.09)*cl;
 star*=1.-ca;
 float sdot=dot(d,s);
 col+=sunT*(smoothstep(.9985,.99885,sdot)*1.2+pow(sdot*.5+.5,600.)*.5)*(1.-ca*.9)*(1.-oc);
 col=min(col,vec3(1.3));
 if(moonOn>.5){vec2 m=(gl_FragCoord.xy-moonUv*res)/(res.y*.075);float r2=dot(m,m);
  col+=vec3(.5,.6,.8)*.12*exp(-sqrt(r2)*.9)*(1.-ca);
  if(r2<1.){vec3 n=vec3(m,sqrt(1.-r2));vec3 l=vec3(sin(moonPhase),0,-cos(moonPhase));
   float litm=smoothstep(-.06,.06,dot(n,l));float sur=.9-.3*(sn(m*2.)*.5+.5);
   vec3 mc=vec3(1.,.97,.9)*sur*litm+vec3(.05,.06,.09)*(1.-litm);
   col=mix(col,mc,smoothstep(1.,.93,r2)*(1.-ca*.85));}}
 col+=star*vec3(.95,.97,1.);
 col=mix(col,cc,ca);
 // lightning
 float seg=floor(t*.55),lt=fract(t*.55);
 float fl=storm*step(.35,hash(vec2(seg,7.)))*(exp(-lt*30.)+.7*exp(-abs(lt-.07)*45.));
 col+=vec3(.75,.8,1.)*fl*(.25+.75*ca);
 // rain: few fine streaks at three depths
 float ra=0.;
 for(int k=0;k<3;k++){float fk=float(k);vec2 p=uv*vec2(26.*asp,4.)*(1.+fk*.7);p.x+=p.y*.18;p.y+=t*(4.5+fk*1.8)+fk*3.1;
  vec2 c2=floor(p),f=fract(p);float hh=hash(c2+fk*17.);float x=.15+.7*hash(c2+fk*5.+.5);
  ra+=step(.8,hh)*smoothstep(.035,.0,abs(f.x-x))*smoothstep(0.,.45,f.y)*smoothstep(1.,.65,f.y)*(.42-fk*.1);}
 col=mix(col,vec3(.8,.85,.93),clamp(ra,0.,1.)*rain);
 // snow: six depths, soft round flakes that sway on their own
 float sn2=0.;
 for(int k=0;k<6;k++){float fk=float(k);float sc2=2.6+fk*3.2;
  vec2 p=vec2(uv.x*asp,uv.y)*sc2;
  float sp2=(.5+.55/(1.+fk*.5));p.y+=t*sp2*.9+fk*7.3;p.x+=t*.12+fk*1.7;
  vec2 c2=floor(p);vec2 f=fract(p);float hh=hash(c2+fk*11.);
  float ph=hash(c2+fk*3.7)*6.28;
  vec2 q=vec2(.5+.28*sin(t*(.6+hh*.8)+ph),.2+.6*hash(c2+fk*9.1));
  float rr=mix(.12,.06,fk/5.)*(.7+.6*hash(c2+fk*2.3));
  float blur=mix(.9,.45,fk/5.);
  float dd=length((f-q)*vec2(1.,1.));
  float fl2=exp(-pow(dd/rr,2.)/blur)*step(.18,hh);
  sn2+=fl2*mix(.95,.45,fk/5.);}
 col=mix(col,vec3(.97,.98,1.),clamp(sn2,0.,1.)*snow);
 col=mix(col,vec3(.82,.85,.9)*mix(.4,1.,day),snow*.12*(1.-uv.y*.5));
 gl_FragColor=vec4(pow(max(col,0.),vec3(.95)),1.);}`;

/** One live sky: its canvas, context and the weather it shows. There are two: the today card's
 *  (`sky`) and the weather page's top box (`heroSky`, for the city chosen there). */
function makeSky(selector, moon, az) {
  return { selector, moon, az, canvas: null, gl: null, u: {}, data: null, city: null, raf: 0, last: 0, t0: performance.now(), failed: false };
}
// Where the moon sits and how far to the sides the sun goes, so neither falls behind the words:
// the today card has its date on the right and the temperature on the left, the weather page's
// box its city on the right and the day's range on the left.
const sky = makeSky('.today-card.live-sky', [.36, .76], .48);
const heroSky = makeSky('.wx-hero-card.live-sky', [.5, .7], .16);
const SKIES = [sky, heroSky];

function skyInit(k) {
  const cv = document.createElement('canvas');
  cv.className = 'sky-canvas';
  cv.setAttribute('aria-hidden', 'true');
  const gl = cv.getContext('webgl', { antialias: false, premultipliedAlpha: false, powerPreference: 'low-power' });
  if (!gl) { k.failed = true; return; }
  const make = (type, text) => { const s = gl.createShader(type); gl.shaderSource(s, text); gl.compileShader(s); if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s)); return s; };
  try {
    const p = gl.createProgram();
    gl.attachShader(p, make(gl.VERTEX_SHADER, 'attribute vec2 p;void main(){gl_Position=vec4(p,0,1);}'));
    gl.attachShader(p, make(gl.FRAGMENT_SHADER, SKY_SHADER));
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(p));
    gl.useProgram(p);
    gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0);
    gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
    for (const n of ['res', 't', 'sunAlt', 'sunAz', 'cover', 'rain', 'snow', 'storm', 'moonPhase', 'moonOn', 'moonUv']) k.u[n] = gl.getUniformLocation(p, n);
  } catch (e) { console.warn('sky', e); k.failed = true; return; }
  cv.addEventListener('webglcontextlost', e => { e.preventDefault(); k.failed = true; skyFallback(k); });
  k.canvas = cv; k.gl = gl;
}

/** Without WebGL: a gradient in the colours of the time of day. */
function skyFallback(k) {
  const card = document.querySelector(k.selector);
  if (!card || state.settings?.lite) return;
  const a = k.data?.sun ?? 30;
  card.style.background = a > 8 ? 'linear-gradient(180deg,#2f74d0,#9fd0f6)' : a > -2 ? 'linear-gradient(180deg,#3b5a9a,#ffa66a)'
    : a > -12 ? 'linear-gradient(180deg,#1f2a5e,#c47a8a)' : 'linear-gradient(180deg,#040916,#182a55)';
}

function skyUniforms(k) {
  const gl = k.gl, u = k.u, d = k.data || { sun: 30, hour: -20, moon: 90, cover: .2, rain: 0, snow: 0, storm: 0 };
  const rad = Math.PI / 180;
  gl.uniform1f(u.sunAlt, d.sun * rad);
  // morning sun on the left (east, facing south), evening sun on the right
  gl.uniform1f(u.sunAz, Math.max(-k.az, Math.min(k.az, d.hour / 90 * .45)));
  gl.uniform1f(u.cover, d.cover);
  gl.uniform1f(u.rain, d.rain);
  gl.uniform1f(u.snow, d.snow);
  gl.uniform1f(u.storm, d.storm);
  gl.uniform1f(u.moonPhase, d.moon * rad);
  gl.uniform1f(u.moonOn, d.sun < -4 && d.moon > 12 && d.moon < 348 ? 1 : 0);
  gl.uniform2f(u.moonUv, k.moon[0], k.moon[1]);
}

function skyDraw(k, now) {
  const cv = k.canvas, gl = k.gl;
  const w = Math.round(cv.clientWidth * Math.min(devicePixelRatio || 1, 1.5)), h = Math.round(cv.clientHeight * Math.min(devicePixelRatio || 1, 1.5));
  if (!w || !h) return;
  if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; gl.viewport(0, 0, w, h); }
  gl.uniform2f(k.u.res, w, h);
  gl.uniform1f(k.u.t, ((now - k.t0) / 1000) % 3600);
  gl.drawArrays(gl.TRIANGLES, 0, 3);
}

// Moving only while you are using the window: on the desktop widgets, or with a video playing
// beside the window, a still picture is drawn (a moving sky at 30 frames a second costs the
// graphics card time that a video needs).
const skyStill = () => matchMedia('(prefers-reduced-motion: reduce)').matches || desk || !document.hasFocus();
/** At most 30 frames a second, only while the sky is on the page and the window is used. */
function skyLoop(k, now) {
  k.raf = 0;
  if (!k.canvas?.isConnected || document.hidden) return;
  if (now - k.last >= 33) { k.last = now; skyDraw(k, now); }
  if (!skyStill()) k.raf = requestAnimationFrame(t => skyLoop(k, t));
}
function skyWake(k) {
  if (!k || !k.selector) { SKIES.forEach(skyWake); return; }
  if (k.failed || !k.canvas?.isConnected) return;
  if (skyStill()) { skyDraw(k, k.stillAt || (k.stillAt = performance.now())); return; }
  k.stillAt = 0;
  if (!k.raf) k.raf = requestAnimationFrame(t => skyLoop(k, t));
}

function mountOn(k) {
  const card = document.querySelector(k.selector);
  if (!card) return;
  // the light mode: a plain card, no sky drawn at all
  if (state.settings?.lite) { k.canvas?.remove(); card.classList.remove('gl'); card.style.background = ''; return; }
  if (!k.canvas && !k.failed) skyInit(k);
  if (k.failed) return skyFallback(k);
  card.prepend(k.canvas);
  card.classList.add('gl');
  skyUniforms(k);
  skyWake(k);
}
async function refreshOn(k) {
  if (state.settings?.lite) return;
  try { k.data = await invoke('sky', { city: k.city }); } catch { return; }
  if (k.failed) return skyFallback(k);
  if (k.gl) { skyUniforms(k); skyWake(k); }
}

/** Puts the sky behind the today card just drawn. */
function skyMount() { mountOn(sky); }
/** Asks for the sky again: now and then, and when the weather or settings change. */
async function skyRefresh() { await refreshOn(sky); if (heroSky.city != null) refreshOn(heroSky); }

/** The weather page's top box: the sky of the city shown there. */
async function heroSkyMount(city) {
  if (heroSky.city !== city || !heroSky.data) { heroSky.city = city; heroSky.data = null; await refreshOn(heroSky); }
  mountOn(heroSky);
}

document.addEventListener('visibilitychange', () => skyWake());
addEventListener('focus', () => skyWake());
addEventListener('blur', () => setTimeout(() => skyWake(), 0));
matchMedia('(prefers-reduced-motion: reduce)').addEventListener?.('change', () => skyWake());
setInterval(skyRefresh, 5 * 60 * 1000);
