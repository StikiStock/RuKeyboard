// Optional icon regeneration with Node.js and Inkscape. All variants use logo.svg.
const fs = require('fs'), {execFileSync} = require('child_process');
process.chdir(__dirname);
const source = fs.readFileSync('logo.svg','utf8');
function writeIcon(file, sizes, variant) {
  const head = Buffer.alloc(6 + sizes.length * 16);
  head[2]=1;
  head[4]=sizes.length;
  let pos=head.length;
  const images=sizes.map((size,i)=>{
    let svg=source;
    if(variant==='light')svg=svg.replace('#f3f5f9','#394757');
    if(variant==='shell'){
      // Explorer may draw an executable over any background.
      const contour=Math.max(10,Math.ceil(1640/size));
      svg=svg.replace('<path ', '<path stroke="#394757" stroke-linejoin="round" stroke-width="'+contour+'" paint-order="stroke fill" ');
    }
    if(size<28)svg=svg.replace('stroke-width="37"', 'stroke-width="'+Math.round(1024/size)+'"');
    const image=execFileSync('inkscape',['--pipe','--export-type=png','--export-width='+size,'--export-filename=-'],{input:svg});
    const start=6+i*16;
    head[start]=head[start+1]=size%256;
    head[start+4]=1;head[start+6]=32;
    head.writeUInt32LE(image.length,start+8);head.writeUInt32LE(pos,start+12);pos+=image.length;
    return image;
  });
  fs.writeFileSync(file,Buffer.concat([head,...images]));
}
writeIcon('keyboard.ico',[16,20,24,32,40,48,64,128,256],'shell');
for(const variant of ['light','dark'])writeIcon(variant+'.ico',[16,20,22,24,28,30,32,36,40,45,48],variant);
