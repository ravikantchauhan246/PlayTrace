#pragma once
constexpr char reportStart[] = R"HTML(<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'">
<title>PlayTrace • Session report</title>
<style>
*{box-sizing:border-box}body{margin:auto;max-width:1120px;padding:36px 5vw;background:#0b1017;color:#eff4fa;font:15px 'Segoe UI',sans-serif;font-variant-numeric:tabular-nums}
header,nav,.row{display:flex;align-items:center;gap:14px;flex-wrap:wrap}header{justify-content:space-between}
b{font-weight:600}header b{letter-spacing:2px;font-size:14px;color:#63e3c0}h1{font-size:clamp(26px,4vw,44px);font-weight:600;margin:30px 0 8px;letter-spacing:-1px}
small,p,.muted{color:#a8b6c8;font-size:14px;line-height:1.55}p{margin:8px 0 18px}
#stats{display:grid;grid-template-columns:repeat(auto-fit,minmax(160px,1fr));gap:12px;margin:25px 0}
article,section{border:1px solid #263344;background:#121b26;border-radius:14px;padding:18px}
strong{display:block;margin-top:8px;font-size:25px;font-weight:600}section{padding:20px 22px;margin:20px 0}
button{font:inherit;color:#d6e0ef;background:#1a2736;padding:8px 13px;border-radius:7px;cursor:pointer;border:1px solid #304054}
button:hover,button.active{color:#081711;background:#63e3c0;border-color:#63e3c0}
nav{gap:8px}canvas{display:block;width:100%;height:266px;cursor:crosshair;touch-action:pan-y}
#values{min-height:34px;margin-top:18px}#values b{margin-right:14px}input{width:100%;accent-color:#64e3c1}
h2{font-size:18px;margin:0 0 10px}#events{max-height:240px;overflow:auto}.row{padding:10px 0;border-top:1px solid #263344}
.row button{font:14px Consolas,monospace}.row span{margin-left:auto;color:#a8b6c8}footer{padding:0 3px}
</style><header><b>◩ &nbsp; PLAYTRACE</b><small id="date"></small></header>
<h1>Session report</h1><div class="muted" id="sub"></div><div id="stats"></div><p id="verdict"></p>
<section><nav id="tabs"></nav><div id="values"></div><canvas aria-label="Session timeline"></canvas>
<input id="slide" type="range" min="0" value="0" aria-label="Inspect a sample"><small>Move across the chart or use the arrow keys on the slider. Gold lines mark moments you flagged.</small></section>
<section><h2>Moments to review</h2><p>Choose a time to inspect it on the chart. Consecutive samples of the same event are grouped.</p><div id="events"></div></section>
<footer><p id="notes"></p><p>CPU speed is estimated across logical processors. GPU watts come from the NVIDIA driver and may be inaccurate. A power cap alone can occur during normal boost. A low clock flag means at least 80% GPU load and a graphics clock of 310 MHz or less. Short drops between samples can be missed.</p></footer>
<script id="raw" type="text/plain">
)HTML";
constexpr char reportEnd[] = R"HTML(</script>
<script>
'use strict';
const $=id=>document.getElementById(id);
const rows=$('raw').textContent.trim().split('\n').map(s=>s.split(',').map((v,i)=>i===0?v:v===''?null:Number(v)));
const last=rows.length-1,end=rows[last][1],start=rows[0][1],span=Math.max(.001,end-start);
function val(n,u=''){return n==null?'—':n+u}
function peak(k){return rows.reduce((hi,r)=>r[k]==null?hi:Math.max(hi||0,r[k]),null)}
function time(sec){return [Math.floor(sec/3600),Math.floor(sec/60)%60,Math.floor(sec)%60].map(x=>('0'+x).slice(-2)).join(':')}
const sum=k=>rows.filter(r=>r[k]===1).length;
const busy=rows.filter(r=>r[7]>=80&&r[8]!=null), lows=sum(18);
$('date').textContent=rows[0][0].slice(0,19).replace('T','  ·  ')+' local';
$('sub').textContent=time(end)+' recorded   /   '+rows.length+' samples   /   '+rows.filter(r=>r[19]!=null).length+' markers';
const cards=[['Peak CPU load',val(peak(2),'%')],['Peak CPU temp',val(peak(5),' °C')],['Peak GPU temp',val(peak(10),' °C')],['Lowest busy GPU clock',val(busy.reduce((v,r)=>v==null?r[8]:Math.min(v,r[8]),null),' MHz')]];
for(const [name,v] of cards){const a=document.createElement('article');a.innerHTML='<small>'+name+'</small><strong>'+v+'</strong>';$('stats').append(a)}
$('verdict').textContent=(!busy.length?'No samples had both high GPU load and a valid clock. This run cannot test for a busy GPU clock drop.':lows?lows+' of '+busy.length+' busy GPU samples were at or below 310 MHz. Check the markers, temperatures and power flags before drawing conclusions.':'The GPU stayed above 310 MHz across all '+busy.length+' busy samples.')+'   Power cap: '+val(peak(14)==null?null:sum(14))+' samples. Thermal slowdown: '+val(peak(15)==null?null:sum(15))+' samples.';
$('notes').textContent=(peak(5)==null?'CPU temperature was unavailable. For this reading, run GPU-Z with sensor refresh enabled during capture. ':'')+'A dash means no reading. Elapsed times are measured from the start of recording.';
const groups=[['Load',[2,'CPU','%'],[7,'GPU','%'],[3,'Busiest thread','%']],['Clocks',[4,'CPU est.',' MHz'],[8,'GPU',' MHz']],['Temperature',[5,'CPU',' °C'],[10,'GPU',' °C']],['GPU power',[11,'Reported',' W']],['Memory',[6,'RAM',' MiB'],[12,'VRAM',' MiB']]]; 
const colors=['#64e3c1','#ad99ff','#65b9ff'],c=document.querySelector('canvas'),ctx=c.getContext('2d'),slide=$('slide');
let index=0,mode=0;slide.max=last;
groups.forEach((g,n)=>{let b=document.createElement('button');b.textContent=g[0];b.onclick=()=>{mode=n;draw()};$('tabs').append(b)});
function draw(){
 const r=rows[index],lines=groups[mode].slice(1),w=c.clientWidth,h=c.clientHeight,d=devicePixelRatio||1;
 c.width=w*d;c.height=h*d;ctx.scale(d,d);
 Array.from($('tabs').children).forEach((b,i)=>b.classList.toggle('active',i===mode));
 $('values').innerHTML='<b>'+time(r[1])+'</b>'+lines.map(([k,label,unit],i)=>'<b style="color:'+colors[i]+'">'+label+' '+val(r[k],unit)+'</b>').join('')+'<small>'+(['Battery','AC'][r[13]]||'')+'</small>';
 let top=mode===0?100:Math.max(10,Math.ceil(Math.max(...lines.map(([k])=>peak(k)||0))*1.08/10)*10);
 const x=s=>50+Math.max(0,(s-start)/span)*(w-62),y=v=>h-32-v/top*(h-48);
 function line(x1,y1,x2,y2,color){ctx.strokeStyle=color;ctx.beginPath();ctx.moveTo(x1,y1);ctx.lineTo(x2,y2);ctx.stroke()}
 ctx.font='12px Segoe UI';ctx.fillStyle='#a8b6c8';ctx.lineWidth=1;
 for(let i=0;i<=4;i++){const v=top*i/4;line(50,y(v),w-12,y(v),'#2a3747');ctx.fillText(Math.round(v),1,y(v)+4)}
 const n=w<540?2:4;
 for(let i=0;i<=n;i++){const t=start+span*i/n;ctx.fillText(time(t),Math.min(w-56,x(t)-22),h-8)}
 for(const row of rows)if(row[19]!=null)line(x(row[19]),12,x(row[19]),h-32,'#ffc570');
 lines.forEach(([k],j)=>{ctx.strokeStyle=colors[j];ctx.lineWidth=j===2?1:2;ctx.beginPath();let active=false;
 for(const row of rows){if(row[k]==null){active=false;continue}const xx=x(row[1]),yy=y(row[k]);if(active)ctx.lineTo(xx,yy);else ctx.moveTo(xx,yy);active=true}
 ctx.stroke()});
 ctx.lineWidth=1;line(x(r[1]),10,x(r[1]),h-32,'#f3f7ff');
 lines.forEach(([k],j)=>{if(r[k]!=null){ctx.fillStyle=colors[j];ctx.beginPath();ctx.arc(x(r[1]),y(r[k]),4,0,7);ctx.fill()}});
}
function choose(i){index=i;slide.value=i;draw()}
slide.oninput=()=>choose(+slide.value);
c.onpointermove=c.onpointerdown=e=>{let t=start+(e.clientX-c.getBoundingClientRect().left-50)/(c.clientWidth-62)*span;
 let lo=0,hi=last;while(lo<hi){let mid=(lo+hi)>>1;if(rows[mid][1]<t)lo=mid+1;else hi=mid}
 if(lo&&t-rows[lo-1][1]<rows[lo][1]-t)lo--;if(lo!==index)choose(lo)};
function event(i,label,m,s){
 let r=rows[i],div=document.createElement('div');div.className='row';let b=document.createElement('button');b.textContent=time(s??r[1]);b.onclick=()=>{mode=m;choose(i);$('tabs').scrollIntoView({block:'center'})};div.append(b,document.createTextNode(label));
 let info=document.createElement('span');info.textContent='GPU '+val(r[7],'%')+'   /   '+val(r[8],' MHz')+'   /   '+val(r[10],' °C');div.append(info);$('events').append(div)
}
rows.forEach((r,i)=>{
 if(r[19]!=null)event(i,'Your marker',1,r[19]);
 if(i&&r[13]!=null&&rows[i-1][13]!=null&&r[13]!==rows[i-1][13])event(i,r[13]?'Plugged in':'Switched to battery',3);
 for(const [k,label,m] of [[18,'Low clock under load',1],[15,'GPU thermal slowdown',2],[16,'Power brake',3],[17,'Hardware slowdown',1]])
 if(r[k]===1&&(!i||rows[i-1][k]!==1)){let j=i;while(j<last&&rows[j+1][k]===1)j++;event(i,label+' · '+(j-i+1)+' sample'+(j===i?'':'s'),m)}
});
if(!$('events').children.length)$('events').textContent='No markers, power source changes or slowdown events recorded.';
window.onresize=draw;choose(Math.max(0,rows.findIndex(r=>r[18]===1||r[19]!=null)));
</script></html>)HTML";
