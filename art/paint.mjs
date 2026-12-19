// Original vector layers. Draw each pose independently on a 100-unit canvas.
import {writeFileSync} from 'node:fs';
const ink='#522f30',cream='#fff5db',rose='#e45040',sea='#2377b5';
const e=(x,y,a,b,c,s='none',w=2)=>`<ellipse cx="${x}" cy="${y}" rx="${a}" ry="${b}" fill="${c}" stroke="${s}" stroke-width="${w}"/>`;
const p=(d,c,s=ink,w=2)=>`<path d="${d}" fill="${c}" stroke="${s}" stroke-width="${w}"/>`;
const box=(x,y,w,h,r,c,s='none')=>`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" fill="${c}" stroke="${s}" stroke-width="2"/>`;
const g=(t,s)=>`<g transform="${t}">${s}</g>`;
function atlas(file,cols,rows,tiles,px) {
  const cells=tiles.map((s,i)=>g('translate('+100*(i%cols)+' '+100*Math.floor(i/cols)+')',s)).join('');
  writeFileSync('art/'+file+'.svg',`<svg xmlns="http://www.w3.org/2000/svg" width="${cols*px}" height="${rows*px}" viewBox="0 0 ${cols*100} ${rows*100}" stroke-linecap="round" stroke-linejoin="round">${cells}</svg>`);
}
function chef(red,dir,step){
  const coat=red?rose:sea, hair=red?'#71362b':'#4a292a', back=dir===2, side=dir<2;
  let s='';
  for(const sign of [-1,1]){
    const x=50+sign*(side?5+step*9:10),y=88+(side?0:sign*step*4);
    s+=box(x-6,y-13,12,15,5,cream,ink)+e(x+Number(side)*2,y,8,5,'#86462e',ink);
  }
  let b=e(50,69,20,17,cream,ink)+p('M39 59 L61 59 69 81 Q51 88 31 81Z',coat)+p('M35 78Q49 82 65 78','none','#ffceb1');
  if(back)b+=p('M32 69H68 M50 69Q27 58 42 77L50 69Q71 58 60 77Z',cream,cream,3);
  for(const a of [-1,1]){
    const x=side?44+step*9:50+a*19;
    b+=e(x,68,7,8,cream,ink)+e(x,74,6,5,'#ffbf90',ink);
    if(side)break;
  }
  if(red)for(const a of [-1,1]){
    const x=50+a*28;
    b+=e(x,50,10,11,hair,ink)+e(x,43,6,4,coat,ink);
  }
  b+=e(50,44,29,24,hair,ink,3);
  if(!back){
    const dx=side?8:0;
    b+=e(50+dx,49,24,18,'#ffc397',ink)+e(50+dx,48,21,16,'#ffdab1');
    b+=p(side?'M27 39Q59 17 79 38L70 41L63 36Q62 45 52 47L52 39Q48 47 38 50L37 57Q22 54 27 39Z':'M24 39Q46 20 75 37L75 50Q68 49 63 39L62 44L52 38Q48 45 38 45L41 39Q33 49 25 48Z',hair);
    for(const x of side?[64]:[40,60]){
      b+=e(x,51,3.2,4.6,ink)+e(x+1,49,1.25,1.5,'white')+e(x+(x>50&&!side?5:-5),57,4.6,2.6,'#f3917d');
    }
    b+=p(side?'M69 57q3 4 6 0':'M46 57q4 5 8 0','none');
  }else b+=p('M30 47Q33 58 44 59 M52 59Q65 56 68 49','none','#995640',3);
  b+=p('M23 28C7 23 17 3 35 10C39 0 60 0 65 10C82 4 94 25 77 28L75 36Q51 31 25 36Z','#ffe2bf',ink,3);
  b+=p('M24 26C12 19 24 6 36 13Q48 -4 64 13Q79 6 82 21L75 27Q52 22 24 26Z','#fffdf0','none');
  b+=p('M27 30Q53 25 73 30 M40 22L38 17 M60 22L62 17','none','#e7b697',2);
  b+=e(red?32:68,30,3,3,coat);
  s+=g('translate(0 '+(step?-1:0)+')',b);
  return dir===0?g('translate(100 0) scale(-1 1)',s):s;
}
const poses=[];
for(const red of [true,false])for(let dir=0;dir<4;dir++)for(const step of [0,1,-1])poses.push(chef(red,dir,step));
atlas('chefs',6,4,poses,160);
const brass='#ffba50',mint='#659659';
function sprig(x,y){
 return g('translate('+x+' '+y+')',p('M0 0Q-24 -16 -13 -20Q0 -18 0 0Q0 -25 10 -26Q17 -17 0 0Q20 -19 20 -8Q18 0 0 0',mint,'#415c41')+box(-11,-3,22,17,5,'#df795c',ink)+box(-13,-5,26,6,3,'#ffc48c',ink));
}
function wall(night,variant){
 let s=box(0,2,100,98,3,night?'#3b2033':'#995545')+box(2,4,96,90,4,night?'#842e39':'#d78072')+box(8,50,84,39,4,night?'#502337':'#ffb2a0',night?'#cc7940':'#ab5653');
 s+=box(1,0,98,57,5,night?'#642c3b':'#f5b3a7',ink);
 if(night){
   for(let a=10;a<100;a+=20)s+=p('M'+a+' 6v44','none','#b95042',3);
   s+=p('M50 6L72 28 50 50 28 28Z','#c63835',brass)+p('M50 14L54 24 64 28 54 32 50 42 46 32 36 28 46 24Z',brass,'none');
   s+=box(6,57,88,6,2,brass)+e(50,74,7,8,'#feb656',ink);
   if(variant)s+=p('M50 2V13M50 48V72','none',brass,4)+e(50,31,21,25,'#f4492e',ink)+e(50,31,12,23,'#ffa341')+e(50,31,6,21,'#ffdb76')+box(40,52,20,6,2,brass,ink);
 }else{
   for(let a=0;a<100;a+=20)s+=box(a,2,10,51,1,'#fff0de99')+box(1,a/2+2,98,5,1,'#fff0de88');
   s+=p('M2 55H98','none',cream,4)+box(32,64,36,7,3,brass,ink);
   if(variant)s+=sprig(47,34);
 }
 return s;
}
atlas('walls_detail',4,1,[wall(false,0),wall(false,1),wall(true,0),wall(true,1)],256);
// Miniature map signs. B's animated objects attach above this layer.
const signs=[];
for(let i=1;i<=11;i++){
 const fresh=[1,2,3,5,11].includes(i);
 let s=box(5,6,90,94,13,'#5b29275c')+box(3,3,94,92,12,'#984935',ink)+box(4,1,92,84,12,i===10?brass:fresh?'#b6d49b':'#f4b575',ink)+box(9,6,82,51,10,fresh?'#fff0c5':'#ffe3b4','#b27248');
 if(i===1) s+=g('rotate(-12 50 30)',box(19,16,62,32,7,'#c94446',ink)+[28,43,58,73].map(x=>box(x-4,11,8,40,4,'#ffe2bc',ink)).join('')+box(21,21,59,20,6,'#f47964',ink)+p('M27 27H73','none','#ffc7a0',4));
 if(i===2)s+=p('M66 14C83 32 49 60 25 48C13 38 23 24 42 26L56 17Z','#83438c',ink,3)+p('M52 17L65 15 73 8 78 12 72 20 74 30 63 24 58 31Z',mint,ink)+p('M28 35Q29 31 41 31','none','#e9a5d8',4);
 if(i===3)s+=p('M47 17L44 8H52L55 15','none',mint,5)+[36,64,44,56,50].map(x=>e(x,32,13,18,x===50?'#89aa55':'#427857',ink)).join('')+p('M47 21L46 32','none','#dbd876',3);
 if(i===4)s+=box(21,21,58,28,8,'#d48d45',ink)+e(50,22,29,10,'#ffca77',ink)+p('M23 35Q50 44 77 35M38 20L63 24M45 17L68 20','none','#965032',3)+box(42,11,16,7,3,'#a65137',ink);
 if(i===5)s+=e(39,30,16,20,'#54322d',ink)+e(61,33,17,19,'#b48043',ink)+e(60,33,11,13,'#516050',ink)+e(34,21,4,5,'#c58b61');
 if(i===6)s+=box(19,13,62,36,7,'#df924b',ink)+g('rotate(-24 50 30)',box(26,20,37,19,3,'#fff9e5',ink)+box(61,21,22,8,2,'#774131',ink)+e(32,26,2,2,ink));
 if(i===7)s+=box(23,10,54,42,6,'#6b4950',ink)+box(28,22,44,24,3,'#351f2a',ink)+e(33,16,3,3,brass)+e(43,16,3,3,rose)+p('M40 43Q35 39 43 31L47 35 53 24Q67 38 57 43Z','#ff7429','none')+e(50,40,6,5,'#ffdf67');
 if(i===8)s+=box(33,17,34,34,6,'#739997',ink)+box(28,13,44,8,3,'#b5d8c3',ink)+box(42,8,16,5,2,ink)+p('M43 27V43M56 27V43','none','#354a4d',3);
 if(i===9)s+=[38,32,26].map(y=>e(50,y,28,12,'#fffdf0',ink)).join('')+e(50,26,20,7,'#c6e5e4','#45778a');
 if(i===10)s+=box(18,41,64,9,4,'#904437',ink)+p('M25 40Q27 15 50 16Q73 15 75 40Z',brass,ink,3)+box(44,10,12,6,2,ink)+p('M34 32Q36 25 43 24','none',cream,4);
 if(i===11)s+=g('rotate(-24 50 30)',box(16,18,65,23,11,'#3e8b49',ink)+p('M23 25H65','none','#9ace5c',4)+e(70,35,12,13,'#cbec93','#216240',3)+e(70,35,5,7,'#fcf6b7'));
 signs.push(s+box(8,57,84,32,7,'#fff5dd'));
}
atlas('signs',11,1,signs,160);

// Noon station surrounds. Central opening stays clear for animated objects.
function surround(supply) {
  const frame = supply ? '#bb733a' : '#bd6957';
  const edge = supply ? '#ffd285' : '#ffb8a7';
  let s=box(4,6,93,93,11,'#68311f42')+box(2,2,95,93,10,frame,'#803e2b');
  s+=box(3,1,93,86,10,edge,'#984932')+box(6,3,87,78,8,'#ffedc4');
  s+=box(13,7,74,56,5,'#915636','#ad6445');
  for(const x of [5,87]){
    s+=box(x,10,7,52,3,frame);
    for(let y=11;y<59;y+=8)s+=box(x,y,7,5,2,edge);
  }
  if(supply){
    for(let x=8;x<=86;x+=10)s+=box(x,65,8,23,2,'#d59146','#aa602f');
  }else{
    s+=box(5,61,89,26,4,'#e4927e','#a95340');
    s+=box(9,64,81,3,1,'#ffc8a8');
  }
  s+=box(5,68,89,25,7,'#fff3d9','#a5613d');
  for(const x of [10,89])s+=e(x,80,1.7,1.7,'#d4984e');
  return s;
}
atlas('surrounds',2,1,[surround(true),surround(false)],256);
