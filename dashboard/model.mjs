export const WINDOW=360000, FRESH=60000;
export function validWater(p){return p?.sensorStatus===1 && Number.isFinite(p.distanceCm) && p.distanceCm>=0}
export function value(p,node){
  if(node==='water') return validWater(p)?p.distanceCm:null;
  return Number.isFinite(p?.vibrationG)?p.vibrationG:null;
}
export function assess(w,e,water,quake,now){
  const fresh=p=>p && Number.isFinite(p.receivedAtMs) && p.receivedAtMs<=now+5000 && now-p.receivedAtMs<=FRESH;
  const wf=fresh(w)&&validWater(w), ef=fresh(e)&&value(e,'earthquake')!==null;
  let start=null,confirmed=false,last=null,shaking=null,previous=0,priorTime=0;
  for(const p of water){
    if(last!==null && p.receivedAtMs-last>15000){start=null;confirmed=false}
    if(!validWater(p)||!(p.rateOfRiseCmPerMin>2)){start=null;confirmed=false}
    else{start??=p.receivedAtMs;confirmed=p.receivedAtMs-start>=5000}
    last=p.receivedAtMs;
  }
  for(const p of quake){
    if(p.eventType===2 && (previous!==2||p.receivedAtMs-priorTime>15000))shaking=p.receivedAtMs;
    previous=p.eventType;priorTime=p.receivedAtMs;
  }
  const rapid=wf&&confirmed&&w.rateOfRiseCmPerMin>2,critical=wf&&w.distanceCm<=3;
  const interval=start!==null&&shaking!==null?start-shaking:null;
  const combined=ef&&rapid&&interval!==null&&interval>=0&&interval<=300000;
  let title='Normal conditions',severity='normal';
  if(!wf||!ef){title='Combined assessment unavailable';severity='stale'}
  if(ef&&e.eventType===2&&wf){title='Sustained shaking detected';severity='amber'}
  if(rapid){title='Rapid water rise detected';severity='amber'}
  if(critical){title='Critical water level';severity='coral'}
  if(combined||(critical&&rapid)){title='Potential flash-flood conditions';severity='coral'}
  return {title,severity,wf,ef,rapid,critical,combined,shaking,start,interval};
}
