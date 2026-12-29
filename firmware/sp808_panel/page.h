// http://sp808-screen.local: the SP-808 on a phone, tablet or PC. After the S2000 panel's page. Several fingers and several phones at once.
// To the panel (WebSocket, port 81): 1 key 0/1/2 = up / down / down with SHIFT, 2 shortcut, 3 x-low x-high y 0/1/2 = the finger on the screen, 90h-ish = MIDI.
// From it: 782 bytes = the old LCD as it came in, or a line of text.
#pragma once
static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1,user-scalable=no,viewport-fit=cover"><meta name=theme-color content="#07030f">
<meta name=mobile-web-app-capable content=yes><meta name=apple-mobile-web-app-capable content=yes><title>SP-808ExC NEO</title>
<style>
*{box-sizing:border-box;-webkit-user-select:none;user-select:none;-webkit-touch-callout:none;-webkit-tap-highlight-color:transparent}
body{--back:#07030f;--off:#150c26;--label:#9c82d6;--num:#5cff9a;--key:#1c1033;--hot:#7a3cff;--hotink:#fff;--ink:#c79bff;--mix:linear-gradient(90deg,#9a5cff,#c79bff,#7fa6ff,#5cffd6);
margin:0;min-height:100vh;background:var(--back);color:var(--ink);font:600 13px/1.2 system-ui,"Segoe UI",Roboto,Arial,sans-serif;display:flex;justify-content:center;touch-action:pan-y;overscroll-behavior:none}
#box{width:100%;max-width:1120px;padding:max(10px,env(safe-area-inset-top)) 12px 16px;display:grid;gap:12px;align-content:start}
header{display:flex;align-items:baseline;gap:10px}header b{font-size:21px;letter-spacing:-.5px;font-weight:800;background:var(--mix);-webkit-background-clip:text;background-clip:text;color:transparent}#st{margin-left:auto;color:var(--label);font-weight:500;text-align:right}
#glass{background:var(--back);border:1px solid var(--key);border-radius:10px;padding:10px;box-shadow:0 0 32px -12px var(--hot)}canvas{width:100%;display:block;border-radius:4px;touch-action:none}
button,select{font:inherit;color:var(--ink);background:var(--key);border:0;border-radius:8px;min-height:44px;padding:10px 4px;touch-action:none;box-shadow:inset 0 1px 0 #ffffff1c,0 2px 6px #0006}
button.on{background:var(--hot);color:var(--hotink)}button:focus-visible,select:focus-visible{outline:2px solid var(--num);outline-offset:2px}
.g{display:grid;gap:8px;grid-template-columns:repeat(4,1fr)}.g5{grid-template-columns:repeat(5,1fr)}.g6{grid-template-columns:repeat(6,1fr)}.g3{grid-template-columns:repeat(3,1fr)}section{display:none;gap:10px;align-content:start}section.show{display:grid}
#pads{display:grid;grid-template-columns:repeat(4,1fr);gap:9px}.p{aspect-ratio:1;border-radius:10px;font-size:15px;position:relative;background:var(--key)}.p:after{content:"";position:absolute;left:14%;right:14%;bottom:9%;height:4px;border-radius:2px;background:var(--c);opacity:.65}
.p.on{background:var(--c);color:var(--back);box-shadow:0 0 22px var(--c)}.p.on:after{background:var(--back)}.rec{color:#ff5a4d}.rec.on{background:#e0342a;color:#fff}
#piano{position:relative;height:210px;touch-action:none}#piano button{position:absolute;top:0;min-height:0;border-radius:0 0 7px 7px;padding:0}.w{height:100%;background:#ece6f7;box-shadow:inset 0 0 0 1px #0003}.b{height:62%;background:#120a22;z-index:1}
small{color:var(--label);font-weight:500}#cuts h3{grid-column:1/-1;margin:10px 0 0;font-size:12px;letter-spacing:.12em;color:var(--label)}.cut{text-align:left;padding:12px;min-height:58px}.cut small{display:block;margin-top:3px}.gone section,.gone #tabs{opacity:.45}
@media(min-width:900px){#box{grid-template-columns:1fr 1fr;column-gap:24px}header{grid-column:1/3}#left{grid-column:1}#right{grid-column:2}}
</style><body class=gone><div id=box><header><b>SP-808ExC NEO</b><span id=st>Connecting</span></header>
<div id=left style="display:grid;gap:12px;align-content:start"><div id=glass><canvas id=lcd width=828 height=250 aria-label="The SP-808's screen"></canvas></div>
<div class="g g6" id=move></div><div class="g g6" id=play></div></div>
<div id=right style="display:grid;gap:12px;align-content:start"><div class="g g5" id=tabs></div>
<section id=tPADS><div class=g><button id=hold aria-pressed=false>HOLD</button></div><div id=pads></div></section>
<section id=tBUTTONS><div class="g" id=keys></div><button id=shift aria-pressed=false>SHIFT for the next button</button></section>
<section id=tPIANO><div class=g><select id=ch aria-label="MIDI channel"></select><button id=od>OCTAVE -</button><button id=ou>OCTAVE +</button><button id=pn>ALL OFF</button></div><div id=piano></div><small>Plays Rosetta's KEYS page. Open it first under ROSETTA.</small></section>
<section id=tROSETTA><div class="g g3" id=cuts></div></section>
<section id=tSCREEN><canvas id=glass2 width=400 height=240 aria-label="The colour touch screen"></canvas><small>The colour touch screen, live. Tap it here as you would on the SP-808.</small><div class=g><select id=th aria-label=Colours></select><button id=upd>UPDATE</button></div></section>
</div></div><script>
const $=i=>document.getElementById(i),keep=(k,v)=>{try{if(v===undefined)return localStorage[k];localStorage[k]=v}catch(e){}},el=(t,x,p,c)=>{const e=document.createElement(t);if(x!=null)e.textContent=x;if(c)e.className=c;p.append(e);return e};
let ws,cells=null,look=null,TH=[],hold=0,shift=0,ver='',tm=0;
const raw=(...a)=>{if(ws&&ws.readyState==1)ws.send(new Uint8Array(a))},say=t=>$('st').textContent=t;
// ---- what the SP-808 shows
const g=$('lcd').getContext('2d'),X=[0,4,16,20,24,28,40,44,48,52,64,68,72,76,80,84,88,92,104,108,112,116,120,124,128];
const px=(r,x)=>cells[r*23+(x/6|0)]>>(5-x%6)&1,dig=n=>{const a=[0,6,2,1],b=[5,4,3,7];let s=0;for(let k=0;k<4;k++)s|=px(0,X[n]+k)<<a[k]|px(1,X[n]+k)<<b[k];return s};
function seg(x,y,w,h,k,s){const m=h/2|0,R=[[x+k,y,w-2*k,k],[x+w-k,y+k,k,m-k],[x+w-k,y+m,k,h-m-k],[x+k,y+h-k,w-2*k,k],[x,y+m,k,h-m-k],[x,y+k,k,m-k],[x+k,y+m-(k>>1),w-2*k,k],[x+w+2,y+h-k,k,k]];R.forEach((r,i)=>{g.fillStyle=s>>i&1?look.num:look.off;if(i<7||s>>7)g.fillRect(...r)})}
function draw(){if(!cells||!look)return;g.fillStyle=look.back;g.fillRect(0,0,828,250);for(let i=0;i<12;i++)seg(4+i*34,2,24,46,5,dig(i));for(let i=0;i<4;i++)seg(480+i*28,14,20,34,4,dig(12+i));for(let i=0;i<2;i++){seg(640+i*28,14,20,34,4,dig(20+i));seg(760+i*28,14,20,34,4,dig(23+i))}
 g.fillStyle=look.label;g.font='600 11px system-ui';g.fillText('BPM',480,10);g.fillText('SONG',640,10);g.fillText('BANK',760,10);let ink=look.ink[0];if(look.ink.length>1){ink=g.createLinearGradient(0,0,828,0);look.ink.forEach((c,i)=>ink.addColorStop(i/(look.ink.length-1),c))}
 for(let y=0;y<32;y++)for(let x=0;x<138;x++)if(px(y+2,x)){const t=cells[(y+2)*23+(x/6|0)]>>6;g.fillStyle=t?look.tag[t-1]:ink;g.fillRect(x*6,58+y*6,5,5)}}
function theme(i){if(!TH[i])return;look=TH[i];const s=document.body.style;for(const k of['back','off','label','num','key','hot'])s.setProperty('--'+k,look[k]);s.setProperty('--hotink',look.hotInk);s.setProperty('--ink',look.ink[1]?'color-mix(in srgb,'+look.ink[look.ink.length>>1]+' 45%,#fff)':look.ink[0]);s.setProperty('--mix','linear-gradient(90deg,'+(look.ink[1]?look.ink:[look.ink[0],look.num]).join()+')');
 $('th').value=i;document.querySelector('[name=theme-color]').content=look.back;document.querySelectorAll('.p').forEach(p=>p.style.setProperty('--c',look.ink[Math.round((p.i%4)/3*(look.ink.length-1))]));draw()}
// ---- buttons: down as long as you hold them
const held={};function lift(id){const h=held[id];if(!h)return;delete held[id];if(h.stay)return;h.b.classList.remove('on');raw(1,h.c,0)}
function press(id,b,c){lift(id);held[id]={b,c};b.classList.add('on');raw(1,c,shift?2:1);if(shift)setShift(0)}
function key(p,n,c,cls){const b=el('button',n,p,cls);b.onpointerdown=e=>{e.preventDefault();press(e.pointerId,b,c)};b.onkeydown=e=>{if((e.key==' '||e.key=='Enter')&&!e.repeat){e.preventDefault();e.stopPropagation();press('k',b,c)}};b.onkeyup=()=>lift('k');return b}
[['EXIT',176],['\u25C0',114],['\u25B2',112],['\u25BC',113],['\u25B6',115],['ENTER',177]].forEach(x=>key($('move'),...x));[['|<<',53],['<<',52],['>>',51],['STOP',50],['PLAY',49],['\u25CF REC',48,'rec']].forEach(x=>key($('play'),...x));
[['SONG',128],['SYSTEM',129],['SAMPLE',130],['PAD BANK',32],['LOC 1',64],['LOC 2',65],['LOC 3',66],['LOC 4',67],['STATUS A',96],['STATUS B',97],['STATUS C',98],['STATUS D',99],['FX A',80],['FX B',81],['FX C',82],['FX D',83],['UNDO',240],['MARK',147],['REGION',146],['TRIM',144],['LEVEL',145],['INFO',192],['CLEAR',68],['CLIP',33],['PAD SAMPLING',34],['HOLD',35],['MIC FX',84],['MUTE',243]].forEach(x=>key($('keys'),...x));
const setShift=v=>{shift=v;$('shift').classList.toggle('on',!!v);$('shift').setAttribute('aria-pressed',!!v)};$('shift').onclick=()=>setShift(shift^1);
const pads=[],stay={};for(let r=3;r>=0;r--)for(let c=0;c<4;c++){const i=r*4+c,b=el('button',i+1,$('pads'),'p');b.i=i;pads[i]=b;
 b.onpointerdown=e=>{e.preventDefault();if(hold){if(stay[i]){delete stay[i];b.classList.remove('on');raw(1,16+i,0)}else{stay[i]=1;b.classList.add('on');raw(1,16+i,1)}}else press(e.pointerId,b,16+i)}}
$('hold').onclick=()=>{hold^=1;$('hold').classList.toggle('on',!!hold);$('hold').setAttribute('aria-pressed',!!hold);if(!hold)for(const i in stay){delete stay[i];pads[i].classList.remove('on');raw(1,16+ +i,0)}};
const PK='zxcvasdfqwer1234',GO={ArrowLeft:114,ArrowRight:115,ArrowUp:112,ArrowDown:113,Escape:176,Enter:177};
addEventListener('keydown',e=>{if(e.repeat||e.ctrlKey||e.metaKey||e.altKey||e.target.tagName=='SELECT')return;const i=PK.indexOf(e.key.toLowerCase());if(i>=0)press('p'+i,pads[i],16+i);else if(GO[e.key]){e.preventDefault();raw(1,GO[e.key],1);setTimeout(()=>raw(1,GO[e.key],0),50)}});
addEventListener('keyup',e=>{const i=PK.indexOf(e.key.toLowerCase());if(i>=0)lift('p'+i)});
// ---- piano: MIDI notes
let oct=+(keep('oct')||48);const notes={};for(let i=1;i<15;i++)$('ch').add(new Option('MIDI '+i,i-1));$('ch').value=keep('ch')||0;$('ch').onchange=()=>keep('ch',$('ch').value);
const noff=id=>{const n=notes[id];if(n){delete notes[id];n.b.classList.remove('on');raw(128|n.c,n.n,0)}},non=(id,b)=>{noff(id);const n=oct+b.n,c=+$('ch').value;if(n<0||n>127)return;notes[id]={b,n,c};b.classList.add('on');raw(144|c,n,100)};
(()=>{const P=$('piano');let w=0;for(let n=0;n<25;n++){const k=n%12,bl=[1,3,6,8,10].includes(k),b=el('button',null,P,bl?'b':'w');b.n=n;b.setAttribute('aria-label','Note '+n);b.style.cssText=bl?`left:${w*100/15-2}%;width:4%`:`left:${w*100/15}%;width:${100/15}%`;if(!bl)w++}
 P.onpointerdown=e=>{e.preventDefault();if(e.target.n!=null)non(e.pointerId,e.target);if(e.target.hasPointerCapture&&e.target.hasPointerCapture(e.pointerId))e.target.releasePointerCapture(e.pointerId)};P.onpointermove=e=>{const h=notes[e.pointerId];if(!h)return;const b=document.elementFromPoint(e.clientX,e.clientY);if(b&&b.n!=null&&b!=h.b)non(e.pointerId,b)}})();
const shove=d=>{Object.keys(notes).forEach(noff);oct=Math.min(96,Math.max(0,oct+d));keep('oct',oct)};$('od').onclick=()=>shove(-12);$('ou').onclick=()=>shove(12);$('pn').onclick=()=>{Object.keys(notes).forEach(noff);if(ws&&ws.readyState==1)ws.send('panic')};
for(const t of['pointerup','pointercancel'])addEventListener(t,e=>{lift(e.pointerId);noff(e.pointerId);if(e.pointerId===fin)touch(e,0)});
addEventListener('blur',()=>{Object.keys(held).forEach(lift);Object.keys(notes).forEach(noff)});addEventListener('contextmenu',e=>e.preventDefault());for(const t of['gesturestart','gesturechange'])document.addEventListener(t,e=>e.preventDefault(),{passive:false});
document.addEventListener('touchmove',e=>{if(e.touches.length>1)e.preventDefault()},{passive:false});
// ---- the colour screen itself
let fin=null,seen=-1;const G=$('glass2'),G2=G.getContext('2d');function touch(e,d){const r=G.getBoundingClientRect(),x=Math.max(0,Math.min(399,(e.clientX-r.left)/r.width*400|0)),y=Math.max(0,Math.min(239,(e.clientY-r.top)/r.height*240|0));raw(3,x&255,x>>8,y,d);if(!d)fin=null}
G.onpointerdown=e=>{e.preventDefault();if(fin!==null)return;fin=e.pointerId;G.setPointerCapture(fin);touch(e,1)};G.onpointermove=e=>{if(e.pointerId===fin)touch(e,2)};
async function mirror(){let wait=700;if($('tSCREEN').classList.contains('show')&&!document.hidden)try{const r=await fetch('/screen?seen='+seen);wait=90;if(r.status==200){seen=r.headers.get('X-Seen');const a=new Uint8Array(await r.arrayBuffer()),im=G2.createImageData(400,240);for(let i=0;i<96000;i++){const v=a[i*2]<<8|a[i*2+1];im.data[i*4]=(v>>11)*255/31;im.data[i*4+1]=(v>>5&63)*255/63;im.data[i*4+2]=(v&31)*255/31;im.data[i*4+3]=255}G2.putImageData(im,0,0)}}catch(e){wait=1000}setTimeout(mirror,wait)}
// ---- pages, shortcuts, colours
const T=['PADS','BUTTONS','PIANO','ROSETTA','SCREEN'],tab=t=>{if(!T.includes(t))t='PADS';keep('tab',t);T.forEach((n,i)=>{$('t'+n).classList.toggle('show',n==t);$('tabs').children[i].classList.toggle('on',n==t)});seen=-1};T.forEach(t=>el('button',t,$('tabs')).onclick=()=>tab(t));tab(keep('tab'));mirror();
$('th').onchange=()=>ws&&ws.readyState==1&&ws.send('theme '+$('th').value);$('upd').onclick=()=>location='/update';
async function setup(){try{const j=await(await fetch('/setup')).json();TH=j.themes;$('th').replaceChildren(...TH.map((t,i)=>new Option('COLOURS: '+t.name,i)));$('cuts').replaceChildren();let s=-1;j.cuts.forEach((c,i)=>{if(c[2]!=s){s=c[2];el('h3',j.sheets[s],$('cuts'))}const b=el('button',c[0],$('cuts'),'cut');el('small',c[1],b);b.onclick=()=>raw(2,i)});theme(j.theme);go()}catch(e){say('No contact with the screen board');setTimeout(setup,1500)}}
function go(){ws=new WebSocket('ws://'+location.hostname+':81/');ws.binaryType='arraybuffer';ws.onmessage=e=>{if(typeof e.data!='string'){cells=new Uint8Array(e.data);return draw()}const i=e.data.indexOf(' '),k=e.data.slice(0,i),v=e.data.slice(i+1);
 if(k=='build'){if(ver&&ver!=v)location.reload();ver=v}else if(k=='theme')theme(+v);else if(k=='cut'){say(v=='done'?'There you are':'Did not get there. EXIT, and once more');clearTimeout(tm);tm=setTimeout(()=>say('Connected'),3000)}else if(k=='sp'){clearTimeout(tm);document.body.classList.toggle('gone',v!='1');say(v=='1'?'Connected':v=='2'?'Picture only: this OS takes no buttons':'Waiting for the SP-808')}};
 ws.onclose=()=>{for(const k in held)delete held[k];for(const k in notes)delete notes[k];for(const k in stay)delete stay[k];document.querySelectorAll('.on').forEach(b=>{if(b.closest('#pads,#keys,#move,#play,#piano'))b.classList.remove('on')});document.body.classList.add('gone');say('Lost the screen board, trying again');setTimeout(go,1000)}}
setup();
</script></html>)HTML";
