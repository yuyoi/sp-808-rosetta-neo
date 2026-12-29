// unpacks what pack_test wrote, with the code out of page.h
const fs=require('fs'),path=require('path'),src=fs.readFileSync(path.join(__dirname,'../firmware/sp808_panel/page.h'),'utf8'),i=src.indexOf('function unpack('),unpack=eval('('+src.slice(i,src.indexOf('return out}',i)+11)+')'),b=fs.readFileSync(process.argv[2]);
let p=0,n=0,bad=0,values=0;const t0=process.hrtime.bigint();let spent=0n;
while(p<b.length){const m=b.readUInt16LE(p),len=b.readUInt16LE(p+2),d=new Uint8Array(b.subarray(p+4,p+4+len));p+=4+len;const a=process.hrtime.bigint(),o=unpack(d,0,180,m);spent+=process.hrtime.bigint()-a;const c=m==3?4:2,at=m==2?2:0;let ok=true;for(let i=0;i<180;i++)for(let k=0;k<c;k++)if(o[i*c+k]!=b.readInt16LE(p+(i*4+at+k)*2))ok=false;p+=1440;n++;values+=180*c;bad+=!ok}
console.log(`${n} packets, ${bad} wrong, ${(Number(spent)/1e6/values*176400/10).toFixed(1)} % of one PC core for both outputs`);console.log(bad||!n?'FAIL':'ALL GOOD');process.exit(bad||!n?1:0);
