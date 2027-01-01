const fs=require('fs'),path=require('path');
const root=path.resolve(__dirname,'..');
const build=path.join(root,'build');
fs.mkdirSync(build,{recursive:true});
const test=`
<script>
(async()=>{
 try{
 let record,reader,writes=0;
 window.NDEFReader=class {
   constructor(){reader=this}
   scan(){}
   write(msg){writes++;record={mediaType:mime,data:new DataView(msg.records[0].data.buffer)}}
 };
 function ensure(ok,msg){if(!ok)throw Error(msg)}
 const tap=()=>reader.onreading({serialNumber:'a',message:{records:[record||{mediaType:mime}]}});
 const oldTag=(id,records=[{recordType:'url'}])=>reader.onreading({serialNumber:id,message:{records}});
 await start(true);await oldTag('a');
 ensure(!writes&&!$('replaceTag').hidden,'protect existing record');
 $('replaceTag').click();await oldTag('b');await oldTag('a');
 ensure(!writes&&!$('replaceTag').hidden,'wrong UID cancels overwrite');
 $('replaceTag').click();await oldTag('a');
 ensure(writes===1&&!mode&&record.data.getUint8(5)===8,'replace and sync');
 await start(true);await oldTag('',[record,{recordType:'text'}]);
 ensure(writes===1&&$('replaceTag').hidden,'missing UID');$('cancel').click();
 await start(false);await oldTag('a');$('replaceTag').click();$('cancel').click();
 await start(false);await oldTag('a');ensure(writes===1,'cancel clears overwrite');
 $('replaceTag').click();
 const origWrite=reader.write.bind(reader);let failCount=1;
 reader.write=async msg=>{if(failCount-->0)throw Error('Failed to write due to an IO error: null');return origWrite(msg)};
 await oldTag('a');ensure(writes===1,'write failed while replacing');
 await oldTag('a');
 ensure(writes===2&&record.data.getUint8(5)===0,'retry keeps overwrite permission');
 if(mode)$('cancel').click();
 await start(true);await oldTag('a',[{recordType:'empty'}]);
 ensure(writes===3&&!mode,'blank tag');record=null;
 $('save').click();fields[0][0].value='changed';await $('load').onclick();
 ensure(fields[0][0].value==='你好','draft');
 const output=[];window.Date=class extends Date{constructor(...args){if(!args.length)super(2026,11,26,15,48,0);else super(...args)}};
 for(let preset=0;preset<16;preset++){
   $('preset').selectedIndex=preset;defaults();if(preset>=8&&preset<=11)$('fest').value='cn_lunar';draw();
   if(preset>=6&&preset<=11)ensure(queue.length===1,'default one tap '+preset);
   if(preset>=8&&preset<=11){
     ensure($('preloaded').checked,'cache default');
     writes=0;record=null;await start(false);await tap();
     ensure(writes===1&&!mode,'one tap complete '+preset);
     $('preloaded').checked=false;draw();ensure(queue.length===4,'full assets '+preset);
   }
   ensure(queue.length>0,'empty '+preset);ensure((queue[0][9]&126)===[0,0,32,2,32,6,8,16,88,120,72,104,0,2,0,2][preset],'flags '+preset);
   output.push({name:$('preset').selectedOptions[0].textContent,png:face.toDataURL(),packets:queue.map(a=>btoa(String.fromCharCode(...a)))});
   if(preset>=8 && preset<=11){
     $('preloaded').checked=true;draw();ensure(queue.length===1,'cached packet');
     output[output.length-1].cache=btoa(String.fromCharCode(...queue[0]));
     $('preloaded').checked=true;draw();
   }
   const n=queue.length;writes=0;record=null;
   await start(false);
   for(let i=0;i<n;i++){
     await tap();ensure(writes===i+1,'write '+i);
     if(i===n-1)break;
     await tap();ensure(writes===i+1,'no ack');
     record.data.setUint8(5,i+128);
   }
   ensure(!mode,'complete');
   await start(true);await tap();ensure(record.data.getUint8(5)===8,'sync');
   ensure(!mode,'sync complete');
 }
 // Holiday packs are data in the HTML. A compact pack stays in the single
 // preloaded canvas packet; larger packs append kind=3 resource packets.
 for(const [id,n] of [['off',1],['cn_lunar',1],['cn',3],['us',3],['jp',3],['cn_all',4]]){
   $('preset').selectedIndex=9;defaults();$('preloaded').checked=true;$('fest').value=id;draw();
   ensure(queue.length===n,'festival pack '+id+' packets '+queue.length);
   if(n>1){
     ensure(queue[0].kind===undefined&&queue[1].kind===3&&queue[1][0]===0x52&&queue[1][1]===0,'resource header '+id);
     ensure(queue[n-1][1]===n-2&&queue[n-1][2]===n-1,'resource numbering '+id);
   }
 }
 $('fest').value='cn_all';draw();
 writes=0;record=null;await start(false);
 for(let i=0;i<queue.length;i++){
   await tap();ensure(writes===i+1,'festival write '+i);
   if(i===queue.length-1)break;
   await tap();ensure(writes===i+1,'festival no ack '+i);
   record.data.setUint8(5,i+128);
 }
 ensure(!mode&&writes===4,'festival multi-packet ACK kinds');
 $('preset').selectedIndex=0;defaults();
 $('weight').selectedIndex=0;$('half').checked=true;draw();$('save').click();
 defaults();await $('load').onclick();
 ensure((queue[0][9]&6)===4,'style draft');
 // A quarter-pixel hair on pale skin, a white glint and a red ornament.
 const fine=document.createElement('canvas');fine.width=848;fine.height=416;
 const brush=fine.getContext('2d');
 brush.fillStyle='#ffe6db';brush.fillRect(0,0,848,416);
 brush.fillStyle='#261828';brush.fillRect(81,0,1,416);brush.fillRect(160,0,160,416);
 brush.fillStyle='white';brush.fillRect(200,100,4,4);
 brush.fillStyle='#dd2233';brush.fillRect(400,0,400,416);
 $('preset').selectedIndex=16;defaults();art=fine;draw();
 const rgb=(x,y)=>Array.from(c.getImageData(x,y,1,1).data).slice(0,3).join(',');
 ensure($('dither').value==='ink','default art mode');
 for(let y=0;y<104;y++){
   ensure(rgb(20,y)==='20,20,20','fine hair '+y);
   ensure(rgb(12,y)==='255,255,255','skin '+y);
 }
 ensure(rgb(50,25)==='255,255,255'&&rgb(50,28)==='20,20,20','glint');
 ensure(rgb(125,50)==='189,32,29','red ornament');
 $('redAmt').value=0;draw();
 const mono=c.getImageData(0,0,212,104).data;
 for(let i=0;i<mono.length;i+=4)ensure(mono[i]===mono[i+1],'red disabled');
 $('redAmt').value=45;$('inkDetail').value=78;$('inkShade').value=31;draw();
 const saved=JSON.parse(draft());
 ensure(saved.detail==='78'&&saved.shade==='31','detail saved');
 $('inkDetail').value=65;$('inkShade').value=45;
 const wide=document.createElement('canvas');wide.width=1600;wide.height=900;
 const brush2=wide.getContext('2d');brush2.fillStyle='black';brush2.beginPath();brush2.arc(800,450,300,0,2*Math.PI);brush2.fill();
 art=wide;$('portrait').value=1;$('fit').value='contain';draw();
 function circleSize(){
   const pix=c.getImageData(0,0,104,212).data;
   let width=0,height=0;
   for(let x=0;x<104;x++)width+=pix[(106*104+x)*4]<100;
   for(let y=0;y<212;y++)height+=pix[(y*104+52)*4]<100;
   const box=face.getBoundingClientRect();
   const frame=face.parentElement.getBoundingClientRect();
   ensure(frame.width===box.width&&frame.height===box.height,'portrait frame');
   ensure(Math.abs(box.width*212/104-box.height)<1,'portrait CSS');
   ensure(Math.abs(width-height)<=2,'circle stretched');
   return width;
 }
 ensure(Math.abs(circleSize()-39)<=2,'portrait fit');
 $('fit').value='cover';
 $('portrait').value=0;
 const sample=document.createElement('canvas');sample.width=212;sample.height=104;
 const pen=sample.getContext('2d');pen.fillStyle='#bd201d';pen.fillRect(0,0,212,104);
 pen.fillStyle='black';pen.fillRect(0,0,90,104);pen.fillRect(140,8,64,42);
 art=sample;
 for(const vertical of [0,1])for(const turn of [-1,0,1,2,3]){
   $('preset').selectedIndex=turn<0?16:2;defaults();
   $('portrait').value=vertical;$('clockTurn').value=$('dateTurn').value=Math.max(0,turn);
   $('clockScale').value=6;$('dateScale').value=5;
   $('dock').value=(turn%2?'bottom':'top');draw();
   if(turn>=0){
     const t=objects[0],d=objects[1];
     t.x=turn%2?0:face.width-t.w;t.y=turn%2?0:face.height-t.h;
     draw();
     ensure(!freeData().conflict,'overlap '+vertical+' '+turn);
   }
   ensure(queue.length>0,'layout '+vertical+' '+turn);
   output.push({name:'extra',png:face.toDataURL(),packets:queue.map(a=>btoa(String.fromCharCode(...a)))});
 }
 $('preset').selectedIndex=2;defaults();$('portrait').value=1;
 $('clockScale').value=5;$('dateScale').value=4;$('dateTurn').value=1;$('dock').value='free';draw();
 objects[1].x=0;objects[1].y=12;objects[0].x=22;objects[0].y=65;draw();
 $('inkDetail').value=78;$('inkShade').value=31;draw();
 ensure(queue.length>0,'independent rotation');$('save').click();
 const before=face.toDataURL();defaults();$('inkDetail').value=0;$('inkShade').value=0;await $('load').onclick();ensure($('inkDetail').value==='78'&&$('inkShade').value==='31'&&before===face.toDataURL(),'portrait draft');
 output.push({name:'extra',png:before,packets:queue.map(a=>btoa(String.fromCharCode(...a)))});
 objects[1].x=objects[0].x;objects[1].y=objects[0].y;draw();
 ensure(!queue.length&&$('write').disabled,'overlap check');
 $('portrait').value=0;art=null;
 document.body.dataset.output=btoa(unescape(encodeURIComponent(JSON.stringify(output))));
 $('preset').selectedIndex=0;defaults();draw();document.body.dataset.result='PASS-'+queue.length
 }catch(e){document.body.dataset.result='FAIL-'+e.message}
})();
</script>`;
fs.writeFileSync(path.join(build,'ui.html'),fs.readFileSync(path.join(root,'web/GU440.html'),'utf8').replace('</html>',test+'</html>'));
