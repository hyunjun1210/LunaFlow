// 15-second mobile edit. Reframe actual editor and Unity footage and reuse the trailer's original mix.
// node Shorts.cjs <capture folder> <Unity sequence> <Steam folder> <en|ko> <preview|render>
const fs = require('node:fs')
const path = require('node:path')
const {spawn} = require('node:child_process')
const {once} = require('node:events')
const {createCanvas,loadImage,ImageData,sky,horizon,crescent,diamond,logo,mint,amber,white} = require('./Brand.cjs')
const [source,sequence,root,locale,mode]=process.argv.slice(2)
if(!source||!sequence||!root||!['en','ko'].includes(locale)||!['render','preview'].includes(mode))throw Error('See Shorts.cjs for usage')
const lang=locale.toUpperCase()
const ko=lang==='KO'
const dir=path.join(root,'Social')
const recording=fs.openSync(path.join(source,'editor.rgba'),'r')
const image = new ImageData(1920,1080)
const data=image.data
if(fs.fstatSync(recording).size!==366*data.length)throw Error('Editor recording is incomplete')
const app=createCanvas(1920,1080), a=app.getContext('2d')
const w=1080,h=1920
const stage=createCanvas(w,h), c=stage.getContext('2d')
const bg=createCanvas(w,h), b=bg.getContext('2d')
sky(b,w,h,.89,.50,40)
horizon(b,w,h,.945)
const pick=(en,kr)=>ko?kr:en
const ease=x=>1-(1-Math.max(0,Math.min(1,x)))**3
function edit(i){
  if(typeof i==='string')data.set(fs.readFileSync(path.join(source,i+'.rgba')))
  else if(fs.readSync(recording,data,0,data.length,i*data.length)!==data.length)throw Error('Failed frame '+i)
  a.putImageData(image,0,0)
  return app
}
async function unity(i){return loadImage(path.join(sequence,String(i).padStart(4,'0')+'.png'))}
function type(text,x,y,size,tint=white,max=846,font='LFSemibold'){
  c.font=size+'px '+font
  const sizeNeeded=c.measureText(text).width
  if(sizeNeeded>max)c.font=(size*max/sizeNeeded)+'px '+font
  c.textAlign='center';c.textBaseline='middle';c.fillStyle=tint;c.fillText(text,x,y)
}
function strip(step,i){
  const x=330,y=224
  const progress=step+ease(i/14)
  c.lineWidth=4
  c.strokeStyle='#ffffff47';c.beginPath();c.moveTo(x,y);c.lineTo(x+420,y);c.stroke()
  c.strokeStyle=mint;c.beginPath();c.moveTo(x,y);c.lineTo(x+progress*84,y);c.stroke()
  for(let n=0;n<=5;n++)diamond(c,x+84*n,y,n===step+1?16:12,n>progress?'#70859b':n===step+1?amber:mint,4)
}
function label(text,i){
  c.save()
  c.globalAlpha=.55+.45*ease(i/6)
  type(text,535,335+(1-ease(i/8))*23,74)
  c.restore()
}
function border(top,bottom){
  c.fillStyle='#e9ffff56';c.fillRect(0,top,w,2);c.fillRect(0,bottom-2,w,2)
}
function base(){
  c.drawImage(bg,0,0)
  c.imageSmoothingQuality='high'
}
async function draw(no){
  base()
  if(no<60){
    const shot=await unity(Math.round(no*71/59))
    logo(c,540,258,566)
    type(pick('Animate for Unity 6','Unity 6용 애니메이션'),540,393,67)
    c.drawImage(shot,528,0,1080,1080,0,487,w,w)
    border(487,1567)
    return
  }
  if(no<252){
    const id=no<120?0:no<186?1:2
    const i=no-[60,120,186][id]
    const shot=edit([96+i,156+i,Math.round(i*95/65)][id])
    strip(id,i)
    label([pick('Check skin weights','스킨 가중치 확인'),pick('Pose the hand with IK','손을 끌어 팔 굽히기'),pick('Time the wave','손 흔드는 타이밍 조절')][id],i)
    // Preserve the real viewport, camera and timeline. Crop the surrounding dock panels.
    c.drawImage(shot,522,117,720,690,0,434,w,1035)
    c.drawImage(shot,353,820,1060,210,0,1469,w,214)
    border(434,1683)
    return
  }
  if(no<315){
    const i=no-252
    strip(3,i)
    label(pick('Save to Unity Assets','Assets 폴더에 저장'),i)
    const shot=edit(294+i)
    c.drawImage(shot,420,0,1080,1080,0,434,w,1080)
    c.fillStyle='rgba(7,15,28,.58)';c.fillRect(0,434,w,1080)
    border(434,1514)
    const modal=edit('07-unity')
    const scale=1.32+.042*ease(i/40)
    const mw=682,mh=ko?400:416
    c.save()
    c.shadowColor='#050d1f';c.shadowBlur=36;c.shadowOffsetY=15
    c.drawImage(modal,(1920-mw)/2,(1080-mh)/2,mw,mh,532-mw*scale/2,957-mh*scale/2+42*(1-ease(i/9)),mw*scale,mh*scale)
    c.restore()
    return
  }
  if(no<405){
    const i=no-315
    strip(4,i)
    label(pick('Play it in Unity 6','Unity 6에서 재생'),i)
    const shot=await unity(180+i)
    c.drawImage(shot,510,0,1080,1080,0,434,w,1080)
    border(434,1514)
    return
  }
  const t=ease((no-405)/14)
  crescent(c,806,548,79)
  logo(c,535,863,785+25*t)
  type(pick('3D animation for Unity 6','Unity 6를 위한 3D 애니메이션'),535,1034,58)
  type(pick('Windows  /  Free demo','Windows  /  무료 체험판'),535,1159,42,mint)
}
async function main(){
  fs.mkdirSync(dir,{recursive:true})
  if(mode==='preview'){
    const sample=createCanvas(4*315,2*560), d=sample.getContext('2d')
    d.imageSmoothingQuality='high'
    for(const [i,n] of [24,79,146,230,276,333,395,430].entries()){
      await draw(n);d.drawImage(stage,(i%4)*315,Math.floor(i/4)*560,315,560)
    }
    fs.writeFileSync(path.join(dir,'Cuts-'+lang+'.png'),sample.toBuffer('image/png'))
    return
  }
  const audio=path.join(root,'Trailers','LunaFlow-'+lang+'.mp4')
  if(!fs.existsSync(audio))throw Error('The matching trailer must be rendered first')
  const ff=spawn(process.env.FFMPEG||'ffmpeg',[
    '-hide_banner','-loglevel','error','-y','-f','rawvideo','-pixel_format','rgba','-video_size','1080x1920',
    '-framerate','30','-i','pipe:0','-i',audio,'-map','0:v:0','-map','1:a:0',
    '-vf','scale=out_color_matrix=bt709:out_range=tv,format=yuv420p','-c:v','libx264','-preset','fast','-threads','6',
    '-crf','16','-maxrate','14M','-bufsize','28M','-g','60','-profile:v','high','-level:v','4.2',
    '-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709',
    '-af','atrim=duration=15,afade=t=out:st=14.38:d=0.62','-c:a','aac','-b:a','224k','-ar','48000','-ac','2',
    '-t','15','-movflags','+faststart','-metadata','title=LunaFlow | Pose to Unity 6',
    path.join(dir,'LunaFlow-Short-'+lang+'.mp4')
  ],{stdio:['pipe','ignore','inherit'],windowsHide:true})
  const done=once(ff,'close')
  try{
    for(let i=0;i<450;i++){
      await draw(i)
      if(!ff.stdin.write(stage.data()))await once(ff.stdin,'drain')
      if(i%90===0)console.log(lang,'frame',i)
    }
  }finally{ff.stdin.end()}
  const [code]=await done
  if(code!==0)throw Error('Encoding failed '+code)
  console.log('Rendered 450 frames',lang)
}
main().catch(e=>{console.error(e);process.exitCode=1}).finally(()=>fs.closeSync(recording))
