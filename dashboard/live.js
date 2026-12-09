import config from './firebase-config.js';
import {WINDOW,FRESH,validWater,value,assess} from './model.mjs';
const $=id=>document.getElementById(id), put=(id,t)=>$(id).textContent=t;
const fmt=new Intl.DateTimeFormat('en-GB',{timeZone:'Asia/Kolkata',hour:'2-digit',minute:'2-digit',second:'2-digit',hour12:false});
const time=t=>Number.isFinite(t)?fmt.format(new Date(t)):'—';
const digits=(n,d)=>Number.isFinite(n)?n.toFixed(d):'—';
const nodes=['earthquake','water'], label=['Normal','Impact','Sustained event'];
const main=document.querySelector('main');
function rows(id,items){
  $(id).replaceChildren(...items.map(item=>{const el=document.createElement(id==='recent-events-list'?'li':'div');el.className='live-row';el.textContent=item;return el}));
}
let latest={},history={},cleanup=[],epoch=0,offset=0,connected=false;
function reset(){
  epoch++;cleanup.splice(0).forEach(f=>f());main.hidden=true;
  latest={};history={};connected=false;
}
function chart(node,data,start,end,cursor){
  const water=node==='water',el=$(water?'water-chart':'seismic-chart'),color=water?'#2dd4bf':'#fbbf24';
  const upper=Math.max(water?1:0.05,...data.map(p=>value(p,node)??0))*1.08;
  const x=t=>48+540*(t-start)/WINDOW,y=v=>178-158*v/upper;
  let path='',previous=null;
  for(const p of data){
    const v=value(p,node);
    if(v===null){previous=null;continue}
    path+=(previous===null||p.receivedAtMs-previous>15000?'M':'L')+x(p.receivedAtMs).toFixed(1)+' '+y(v).toFixed(1)+' ';
    previous=p.receivedAtMs;
  }
  const axis=[0,.5,1].map(k=>'<path stroke="#283448" d="M48 '+y(upper*k)+'H588"/><text x="1" y="'+y(upper*k)+'">'+digits(upper*k,water?1:2)+'</text>').join('');
  el.innerHTML='<g font-size="11" fill="#a9b6c6">'+axis+'<text x="48" y="205">'+time(start)+'</text><text x="588" y="205" text-anchor="end">'+time(end)+'</text></g><path fill="none" stroke="'+color+'" stroke-width="2" d="'+path+'"/><path stroke="#a9b6c6" stroke-dasharray="3 4" d="M'+x(cursor)+' 12V180"/>';
  const sample=data.filter(p=>p.receivedAtMs<=cursor).at(-1);
  const n=sample && cursor-sample.receivedAtMs<=15000?value(sample,node):null;
  put(water?'inspector-water':'inspector-seismic',digits(n,water?2:3)+(water?' cm':' g'));
}
function draw(){
  const now=Date.now()+offset,from=now-WINDOW,w=latest.water,e=latest.earthquake;
  const data={};
  for(const node of nodes){
    const map=new Map(history[node]||[]),p=latest[node];
    if(p)map.set(p.gatewayBootId+'-'+p.sequence,p);
    data[node]=[...map.values()].filter(r=>Number.isFinite(r.receivedAtMs)&&r.receivedAtMs>=from&&r.receivedAtMs<=now).sort((a,b)=>a.receivedAtMs-b.receivedAtMs);
  }
  const m=assess(w,e,data.water,data.earthquake,now);
  const status=(p,water)=>!p?'Waiting for packet':!Number.isFinite(p.receivedAtMs)?'Clock unsynchronized':now-p.receivedAtMs>FRESH?'Stale':water&&!validWater(p)?'Sensor error':'Reporting';
  const ws=status(w,true),es=status(e,false);
  put('assessment-time',time(now)+' IST');put('situation-headline',m.title);
  put('situation-badge-text','PROTOTYPE · '+(m.severity==='coral'?'HIGH HAZARD':m.severity.toUpperCase()));
  applySeverityChrome(m.severity);
  const reasons=[m.shaking!==null?'Sustained event observed '+time(m.shaking):'No sustained event in window',m.rapid?'Rapid rise since '+time(m.start):'Water: '+ws,m.critical?'Critical gap ≤3 cm':'',m.combined?Math.round(m.interval/1000)+' s between onsets':'',!m.ef||!m.wf?'Combined evidence incomplete':''].filter(Boolean);
  put('situation-evidence',reasons.join(' · '));put('why-interval-badge',m.combined?Math.round(m.interval/1000)+' s apart':'Latest 6 minutes');
  rows('causal-chain-grid',reasons);$('causal-chain-grid').style.display='block';
  put('seismic-class-badge',es==='Reporting'?(label[e.eventType]??'Unknown'):es);
  put('seismic-peak-val',digits(e?.peakVibrationG,3));put('seismic-peak-time','Peak reported by Uno');
  put('seismic-curr-val',digits(value(e,'earthquake'),3));put('seismic-curr-note','Duration '+(e?.durationMs??'—')+' ms · Crossings '+(e?.crossings??'—'));
  put('seismic-freq',digits(e?.frequencyHz,2)+' Hz');put('seismic-updated',time(e?.receivedAtMs)+' IST');
  put('water-gap-val',digits(value(w,'water'),2));put('water-rate-val',digits(validWater(w)?w.rateOfRiseCmPerMin:null,2));
  put('water-trend-label','Trend: '+(['Stable','Rising','Falling','Waiting'][w?.trend]??'—'));
  put('water-health',ws);put('water-band',validWater(w)?'Level '+w.threatLevel:'—');put('water-updated',time(w?.receivedAtMs)+' IST');
  put('water-threat-badge',ws==='Reporting'?'Threat level '+w.threatLevel:ws);
  const events=[];
  for(const node of nodes){
    let prev=null;
    for(const p of data[node]){
      const state=node==='water'?(validWater(p)?'Water level '+p.threatLevel+' · '+(['Stable','Rising','Falling','Waiting'][p.trend]??'Unknown'):'Water sensor error'):'Vibration: '+(label[p.eventType]??'Unknown');
      if(state!==prev)events.push([p.receivedAtMs,state]);prev=state;
    }
  }
  if(m.combined)events.push([m.start+5000,'Rapid rise following sustained shaking']);
  rows('recent-events-list',events.sort((a,b)=>b[0]-a[0]).slice(0,8).map(([t,s])=>time(t)+' · '+s));
  rows('system-overview-list',['Nano / water: '+ws+' · '+time(w?.receivedAtMs),'Uno / earthquake: '+es+' · '+time(e?.receivedAtMs),'ESP32: latest timestamped reception '+time(Math.max(w?.receivedAtMs||0,e?.receivedAtMs||0)||undefined)]);
  put('hardware-diag-text','Freshness uses gateway reception time. Delayed uploads can appear stale.');
  put('guidance-text',m.severity==='stale'?'Check node power, radio reception and the gateway clock.':m.severity==='normal'?'Continue monitoring both feeds.':'Verify the readings and consult official local alerts for real-world guidance.');
  const cursor=from+WINDOW*Number($('timeline-scrubber').value)/360;
  put('inspector-time',time(cursor)+' IST');for(const node of nodes)chart(node,data[node],from,now,cursor);
}
function applySeverityChrome(s){
 const color={coral:'#fb7185',amber:'#fbbf24',normal:'#34d399',stale:'#94a3b8'}[s];
 for(const id of ['situation-accent-bar','situation-dot','situation-ping'])$(id).style.backgroundColor=color;
 $('situation-badge').style.color=color;
}
async function start(){
  $('login').hidden=true;
  if(!config.apiKey||!config.databaseURL||!config.authDomain){put('connection','Live mode needs the public Firebase Web settings in dashboard/firebase-config.js. Demo scenarios are available.');return}
  const version='https://www.gstatic.com/firebasejs/11.10.0/';
  const [{initializeApp},authLib,dbLib]=await Promise.all(['firebase-app.js','firebase-auth.js','firebase-database.js'].map(name=>import(version+name)));
  const app=initializeApp(config),auth=authLib.getAuth(app),db=dbLib.getDatabase(app);
  await authLib.setPersistence(auth,authLib.browserSessionPersistence);
  $('login').onsubmit=async ev=>{
    ev.preventDefault();const inputs=$('login').querySelectorAll('input');
    try{await authLib.signInWithEmailAndPassword(auth,inputs[0].value.trim(),inputs[1].value)}
    catch(err){put('connection','Sign-in failed: '+err.code)}
    finally{inputs[1].value=''}
  };
  $('logout').onclick=()=>authLib.signOut(auth);
  authLib.onAuthStateChanged(auth,user=>{
    reset();$('login').hidden=!!user;$('logout').hidden=!user;
    if(!user){put('connection','Sign in with the read-only viewer account.');return}
    put('connection','Connecting to telemetry…');
    const session=epoch,ready=new Set();
    function refresh(){
      if(session!==epoch)return;
      main.hidden=!connected||ready.size!==4;
      put('connection',!connected?'Connecting or reconnecting to Firebase…':ready.size!==4?'Reading telemetry…':'Connected to Firebase · live receiver data');
      if(!main.hidden)draw();
    }
    function watch(q,callback){
      cleanup.push(dbLib.onValue(q,snap=>{if(session===epoch){callback(snap);refresh()}},err=>{
        if(session!==epoch)return;
        reset();put('connection','Read failed: '+err.code+'. Check the viewer UID, database URL and published rules. Sign out to retry.');
      }));
    }
    const at=path=>dbLib.ref(db,path);
    watch(at('.info/serverTimeOffset'),s=>offset=Number(s.val())||0);
    watch(at('.info/connected'),s=>connected=s.val()===true);
    for(const node of nodes){
      watch(at('telemetry/latest/'+node),s=>{latest[node]=s.val();ready.add('latest/'+node)});
      watch(dbLib.query(at('telemetry/history/'+node),dbLib.orderByChild('receivedAtMs'),dbLib.limitToLast(900)),s=>{
        const map=new Map();s.forEach(child=>{const p=child.val();if(p&&typeof p==='object')map.set(child.key,p)});
        history[node]=map;ready.add('history/'+node);
      });
    }
    const timer=setInterval(()=>{if(!main.hidden)draw()},1000);cleanup.push(()=>clearInterval(timer));
  });
}
const slider=$('timeline-scrubber');slider.max=360;slider.value=360;slider.oninput=()=>{if(!main.hidden)draw()};
for(const id of ['seismic-chart','water-chart']){
 $(id).addEventListener('pointermove',ev=>{
   const rect=$(id).getBoundingClientRect();
   slider.value=Math.round(Math.max(0,Math.min(1,((ev.clientX-rect.left)/rect.width*600-48)/540))*360);
   if(!main.hidden)draw();
 });
}
start().catch(err=>{reset();put('connection','Firebase startup failed. Check the public configuration and internet connection. '+(err.code??err.message))});
