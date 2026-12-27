// Outputs lossless, unmodified 16:9 application screenshots. Each result is decoded and checked.
const path = require('node:path')
const fs = require('node:fs')
const {createCanvas, ImageData, loadImage} = require('./Brand.cjs')
const [en,ko,out]=process.argv.slice(2)
const names=['01-motion','02-rig','04-ik','05-effects','06-preview','07-unity']
const width=1920,height=1080
const master=createCanvas(width,height)
const context=master.getContext('2d')
const pixels=new ImageData(width,height)
async function main(){
  for(const [source,locale] of [[en,'english'],[ko,'koreana']]){
    const dir=path.join(out,'Screenshots',locale)
    fs.mkdirSync(dir,{recursive:true})
    for(const [i,item] of names.entries()){
      const raw=fs.readFileSync(path.join(source,item+'.rgba'))
      if(raw.length!==width*height*4)throw Error('Wrong size '+item)
      pixels.data.set(raw)
      context.putImageData(pixels,0,0)
      const file=path.join(dir,'0'+(i+1)+'-'+item.slice(3)+'_'+locale+'.png')
      fs.writeFileSync(file,master.toBuffer('image/png'))
      const decoded=await loadImage(file)
      context.clearRect(0,0,width,height)
      context.drawImage(decoded,0,0)
      if(!Buffer.from(context.getImageData(0,0,width,height).data).equals(raw))throw Error('Roundtrip mismatch '+file)
      console.log('Exact',locale,item)
    }
  }
}
main().catch(e=>{console.error(e);process.exitCode=1})
