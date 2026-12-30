// Optional artwork generator. Node.js + sharp, Liberation Sans and Serif.
// The build uses the checked-in PNG. All dimensions below are logical pixels.
const sharp = require('sharp'), path=require('path');
const parts=[];
const add=t=>parts.push(t);
const fill=s=>s.startsWith('#')?s:'url(#'+s+')';
function grad(id,stops,rad=false,diag=false){
  let tag=rad?'radialGradient':'linearGradient';
  add('<'+tag+' id="'+id+'" '+(rad?'cx="45%" cy="56%" r="62%"':('x1="0" x2="'+(diag?1:0)+'" y1="0" y2="1"'))+'>');
  stops.forEach((c,i)=>add('<stop offset="'+i/(stops.length-1)+'" stop-color="'+c+'"/>'));
  add('</'+tag+'>')
}
function rect(x,y,w,h,r,c,ex=''){add('<rect x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" rx="'+r+'" fill="'+fill(c)+'" '+ex+'/>')}
function circ(x,y,r,c,ex=''){add('<circle cx="'+x+'" cy="'+y+'" r="'+r+'" fill="'+fill(c)+'" '+ex+'/>')}
function line(x,y,a,b,c,w=1,o=1){add('<path d="M'+x+' '+y+' L'+a+' '+b+'" stroke="'+c+'" stroke-width="'+w+'" opacity="'+o+'" stroke-linecap="round"/>')}
function label(x,y,t,size,sp=1,col='#e5dfd3',bold=true,serif=false){
  add('<text text-anchor="middle" x="'+x+'" y="'+y+'" font-family="Liberation '+(serif?'Serif':'Sans')+'" font-size="'+size+'" font-weight="'+(bold?700:400)+'" letter-spacing="'+sp+'" fill="'+col+'">'+t+'</text>')
}
add('<svg width="2160" height="940" viewBox="0 0 1080 470" xmlns="http://www.w3.org/2000/svg"><defs>');
grad('face',['#a7a1b4','#77758e','#68667d','#57556d','#737188','#56566d'],false,true);
grad('plate',['#393734','#242423','#171819']);
grad('plate2',['#302f2e','#232321','#252523','#191919']);
grad('edge',['#a59e93','#575658','#272627','#121318','#474643']);
grad('rim',['#101013','#383738','#111115','#837f78']);
grad('steel',['#655f58','#f7f1dd','#a49e91','#4c4540','#c3bcac'],false,true);
grad('steel2',['#fffdf1','#d2ccba','#78746f'],false,true);
grad('lamp',['#fff1a5','#ffd96a','#ffb82f','#de7612'],true);
grad('shadow',['#151313','#151310','#232222','#2e2e2e'],true);
grad('knob',['#81817a','#3d3c3a','#171718','#353432','#09090a'],false,true);
grad('core',['#52514e','#373634','#1f1f1f','#101010'],false,true);
grad('button',['#54514d','#363533','#282726','#21201e']);
grad('gold',['#fff0af','#fbd081','#e6a74c','#d88825']);
grad('glass',['#101313','#161b1b','#0d1111']);
add('</defs>');
let seed=33;
function rand(){seed=(seed*16807)%2147483647;return seed/2147483647;}
function screw(x,y,r=7){
 circ(x,y+1,r+2,'#ffffff','opacity=".18"');
 circ(x,y,r+2,'#151518');circ(x,y,r,'steel');circ(x,y,r*.73,'steel2');
 let a=rand()*3;
 let u=Math.cos(a)*r*.54, v=Math.sin(a)*r*.54;
 line(x-u,y-v+1,x+u,y+v+1,'#fcf6e0',1.4,.65);line(x-u,y-v,x+u,y+v,'#373333',1.6);
}
function button(x,y,w,h,g=false) {
 rect(x-3,y-3,w+6,h+7,7,'rim'); rect(x-2,y-2,w+4,h+4,6,'#070809');
 rect(x,y,w,h,4,g?'gold':'button','stroke="'+(g?'#fff2af':'#605c55')+'" stroke-width=".8"');
 line(x+5,y+1,x+w-5,y+1,g?'#fff3c9':'#a39d8f',.65,.62);
}
rect(0,0,1080,470,0,'#0f0e14');rect(2,2,1076,466,7,'edge');rect(4,4,1072,462,6,'face');
for(let i=0;i<2750;i++) {
 let x=rand()*1072+4,y=rand()*460+5;
 line(x,y,Math.min(1075,x+30+rand()*290),y,rand()>.52?'#ffffff':'#100f26',.3+rand()*.6,.014+rand()*.065);
}
line(10,5,1070,5,'#fdf7ff',1,.48);
for(let x of [23,1057]) {
 for(let y of [35,435]) screw(x,y,8.4);
 for(let y of [130,340]) {
   rect(x-7,y-19,14,38,7,'rim');rect(x-5,y-17,10,34,5,'#09090b');
 }
}
for(let [x,y,w,h,r] of [[302,23,732,262,16],[302,298,732,150,16]]) {
 rect(x-2,y-2,w+4,h+5,r+2,'rim');rect(x,y,w,h,r,'#0c0c0e');
 rect(x+1.5,y+1.5,w-3,h-3,r-1,'plate2','stroke="#565451" stroke-width="1"');
 for(let xx of [x+12,x+w-12]) for(let yy of [y+12,y+h-12]) screw(xx,yy,4.2);
}
// Illuminated, recessed moving-coil meter.
const mx=167, my=243;
function polar(a,r){a*=Math.PI/180;return [mx+Math.sin(a)*r,my-Math.cos(a)*r]}
function arc(a,b,r,c,w){
 let [x,y]=polar(a,r), [u,v]=polar(b,r);
 add('<path fill="none" d="M'+x+' '+y+' A'+r+' '+r+' 0 0 1 '+u+' '+v+'" stroke="'+c+'" stroke-width="'+w+'"/>');
}
function meter(scale,y,c){
 add('<path transform="translate(167 '+(116+y)+') scale('+scale+') translate(-167 -116)" d="M56 79 Q167 27 278 79 Q286 83 282 95 L253 169 Q250 178 242 176 Q167 162 92 176 Q84 178 81 169 L52 95 Q48 83 56 79Z" fill="'+fill(c)+'"/>')
}
meter(1.055,2,'rim');meter(1.035,0,'#151414');meter(.985,0,'edge');meter(.956,0,'#100e0a');meter(.91,0,'lamp');
arc(-30,13,140,'#3a2514',2.0);arc(13,30,140,'#a32c17',4);
let positions=[-30,-22,-14,-6,0,6,13,19,25,30];
positions.forEach((a,k)=>{
 const col=k>6?'#9d2918':'#2e2113'; line(...polar(a,138),...polar(a,147),col,1.5);
 if(k>0) for(let i=1;i<=3;i++) {
   let tt=a-(a-positions[k-1])*i/4;
   line(...polar(tt,139),...polar(tt,143),col,.65)
 }
 let [x,y]=polar(a,156);
 label(x,y+3,['20','12','9','6','4','2','0','1','2','3'][k],10,0,col);
})
label(167,137,'PEAK',11,2,'#452e1a');label(167,150,'dBFS',8,.7,'#563618');
label(117,135,'–',15,0,'#402b14'); label(216,135,'+',12,0,'#952918');
add('<path d="M78 85 Q163 49 268 89 L261 107 Q144 79 78 114Z" fill="white" opacity=".09"/>');
// Engraved two-line wordmark.
for(let [y,t,size,ls] of [[242,'RESAMPLE',35,1.8],[298,'KICKS',59,5.5]]) {
 label(167,y+1.4,t,size,ls,'#302d41',false,true);label(167,y,t,size,ls,'#f4eddf',false,true)
}
line(72,321,121,321,'#ebe2d9',.9,.7);line(213,321,262,321,'#ebe2d9',.9,.7);
label(167,325,'RK  •  01',12,1.7,'#ede9df');
button(72,351,190,46,true);
add('<path d="M108 367 L108 382 L120 374.5 Z" fill="#302212"/>');
label(181,380,'ESCUCHAR',14,1.5,'#322313');
label(179,429,'MIDI',11,1.7,'#f4ecdf');
circ(145,425,6,'rim');circ(145,425,4,'#531818');
// Source, waveform display and take selectors
button(329,41,109,30);label(384,61,'+  ABRIR',13,1.3);
button(843,41,76,30);button(930,41,77,30);
rect(325,84,686,142,9,'rim');rect(327,86,682,138,8,'#060707');rect(330,89,676,132,5,'glass');
for(let i=0;i<=16;i++) line(340+i*41,92,340+i*41,216,'#889e96',.65,i%4===0?.24:.1);
for(let i=0;i<5;i++) line(333,103+i*24.5,1003,103+i*24.5,'#889e96',.65,i===2?.5:.13);
label(353,258,'TOMA',11,1.3);
for(let i=0;i<5;i++) button(390+43*i,239,34,28);
button(798,239,99,28);button(907,239,100,28);
for(let j=0;j<4;j++) {
 let x=388+128*j,y=376;
 label(x,326,['LIMPIEZA','ENTRADA','SALIDA','NIVEL'][j],12,1.6);
 circ(x,y+3,34,'#090a0a');circ(x,y,33,'rim');
 for(let i=-10;i<=10;i++){
   const a=i*13.5*Math.PI/180;
   let p=r=>[x+r*Math.sin(a),y-r*Math.cos(a)];
   line(...p(35),...p(i%5===0?42:39),i===0?'#ffd991':'#e3dacb',i%5===0?1.8:.85,i%5===0?.93:.72)
 }
 circ(x,y,31,'knob');circ(x,y,28.2,'#100f0f');circ(x,y,27.4,'core');
 for(let i=0;i<80;i++) {
    let a=i*Math.PI/40;
    line(x+Math.cos(a)*28.5,y+Math.sin(a)*28.5,x+Math.cos(a)*31,y+Math.sin(a)*31,'#100f0e',.94,.75)
 }
 circ(x,y,24.5,'core','stroke="#aaa49a" stroke-width=".35" stroke-opacity=".48"');
 rect(x-37,414,74,23,5,'rim');rect(x-36,415,72,21,4,'#111311');
}
line(838,317,838,429,'#080909',1.7);line(840,317,840,429,'#57554d',.65);
button(864,323,143,40);button(864,382,143,42,true);
label(936,348,'GUARDAR WAV',12,1);
for(let xx=882;xx<=886;xx+=4) for(let yy=397;yy<=409;yy+=4) circ(xx,yy,1.1,'#513615');
label(946,408,'ARRASTRAR',12,1,'#33230e');
add('</svg>');
sharp(Buffer.from(parts.join(''))).png().toFile(path.join(__dirname,'../Assets/Panel.png'));
