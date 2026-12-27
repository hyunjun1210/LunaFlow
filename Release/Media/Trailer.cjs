// Runtime footage only. Each frame is read from the captured editor or a Unity player sample.
// node Trailer.cjs <capture folder> <Unity sequence> <out> <en|ko> <preview|render> <music.wav>
const fs = require('node:fs')
const path = require('node:path')
const {spawn} = require('node:child_process')
const {once} = require('node:events')
const {createCanvas,loadImage,ImageData,sky,horizon,crescent,diamond,logo,mint,amber,white} = require('./Brand.cjs')
const [editor,unity,out,lang,mode,wav]=process.argv.slice(2)
if(!out||!['ko','en'].includes(lang)||!['preview','render'].includes(mode))throw Error('See Trailer.cjs for usage')
const ko=lang==='ko'
const W=1920,H=1080,size=W*H*4
const file=fs.openSync(path.join(editor,'editor.rgba'),'r')
if(fs.fstatSync(file).size!==366*size)throw Error('Incomplete 30 fps editor recording')
const stage=createCanvas(W,H), c=stage.getContext('2d')
const app=createCanvas(W,H), a=app.getContext('2d')
const image=new ImageData(W,H)
const raw=image.data
const clamp=x=>Math.max(0,Math.min(1,x))
const smooth=x=>clamp(x)*clamp(x)*(3-2*clamp(x))
const ease=x=>1-(1-clamp(x))**3
const pick=(en,kr)=>ko?kr:en
const cards=[
  [0,'jump'],
  [75,'wave','KEYFRAMES','Animate with keyframes','키프레임으로 동작 만들기'],
  [165,'rig','RIG CHECK','Check skin weights','팔과 몸통의 가중치 확인'],
  [225,'ik','INVERSE KINEMATICS','Drag a hand to bend the elbow','손을 끌어 팔꿈치 굽히기'],
  [300,'fx','PARTICLES','Sync particles to the jump','점프에 맞춰 분사 효과 조절'],
  [375,'preview','PREVIEW','Check the walk cycle','걷기 동작 미리 보기'],
  [450,'08-model','OPTIONAL ASSISTANT',['Use your API key','or a local model'],['내 API 키 또는','로컬 모델 연결']],
  [510,'11-review','EXTERNAL MCP',['Review edits','before applying'],['적용 전에','수정 내용 검토']],
  [570,'07-unity','UNITY 6',['Save directly','to Assets'],['Assets 폴더에','바로 저장']],
  [645,'walk','UNITY 6','Play it in Unity 6','같은 동작을 Unity에서 재생'],
  [750,'greet'],[840,'end'],[900,'stop']
]
function label(value,x,y,size,fill=white,weight='LFSemibold',max=Infinity) {
  c.font=size+'px '+weight
  c.fillStyle=fill
  c.textAlign='left'
  c.textBaseline='alphabetic'
  if(c.measureText(value).width>max)c.font=(size*max/c.measureText(value).width)+'px '+weight
  c.fillText(value,x,y)
}
function track(x,y,t,big=false) {
  const span=big?408:110, tick=big?16:10
  c.save();c.translate(x,y)
  c.strokeStyle=mint;c.lineWidth=big?4:3
  c.beginPath();c.moveTo(0,0);c.lineTo(span*ease(t),0);c.stroke()
  for(const stop of [0,.44,1])if(ease(t)>=stop)diamond(c,span*stop,0,stop===1?tick*1.15:tick,stop===1?amber:mint,4)
  c.restore()
}
function section(card){
  const names={wave:'키프레임',rig:'리깅 점검',ik:'손발 이동  /  IK',fx:'파티클',preview:'미리보기','08-model':'선택 기능  /  AI 연결','11-review':'외부 MCP'}
  return ko&&names[card[1]]||card[2]
}
function caption(card,i,n) {
  const late=card[1]==='wave'?12:0
  const show=ease((i-late)/7)*smooth((n-i)/6)
  if(show<=0)return
  const t=ease((i-late)/11)
  c.save();c.globalAlpha=show
  const g=c.createLinearGradient(0,680,0,H)
  g.addColorStop(0,'#040a1800');g.addColorStop(.63,'#040a18d8');g.addColorStop(1,'#040a18fd')
  c.fillStyle=g;c.fillRect(0,680,W,400)
  c.translate(91,22*(1-t))
  track(12,869,(i-late)/13)
  label(section(card),154,878,30,mint)
  label(card[ko?4:3],0,973,ko?67:72)
  c.restore()
}
function showPanel(card,i,n,frame) {
  const t=smooth(i/(n-1)),opening=ease(i/9)
  const cx=1328-16*t,cy=536
  const zoom=(card[1]==='11-review'?1.39:1.49)+.025*t
  sky(c,W,H,.80,.55,82)
  const [sw,sh]=card[1]==='11-review'?[708,544]:card[1]==='07-unity'?[682,ko?400:416]:[678,ko?466:486]
  c.save()
  c.shadowColor='rgba(1,9,20,.7)';c.shadowBlur=40;c.shadowOffsetY=18
  c.drawImage(frame,(W-sw)/2,(H-sh)/2,sw,sh,cx-sw*zoom/2,cy-sh*zoom/2,sw*zoom,sh*zoom)
  c.restore()
  const g=c.createLinearGradient(0,0,906,0)
  g.addColorStop(0,'#081224');g.addColorStop(.65,'#081224fd');g.addColorStop(1,'#08122400')
  c.fillStyle=g;c.fillRect(0,0,906,H)
  c.save();c.globalAlpha=opening
  c.translate(88-14*(1-opening),0)
  track(11,364,i/12)
  label(section(card),154,374,29,mint)
  card[ko?4:3].forEach((line,j)=>label(line,0,493+94*j,ko?78:81,white,'LFSemibold',630))
  if(card[1]==='08-model')
    label(pick('Provider fees may apply','외부 서비스 요금이 발생할 수 있습니다'),0,682,31,'#bdc9dd','LFRegular',623)
  c.restore()
}
function endCard(i) {
  sky(c,W,H,.75,.5,18)
  horizon(c,W,H,.86)
  crescent(c,1510+16*smooth(i/60),237,78)
  c.save()
  const t=ease(i/9)
  c.translate(0,20*(1-t))
  logo(c,960,421,1080+12*smooth(i/60))
  const sub=pick('3D animation for Unity 6','Unity 6를 위한 3D 애니메이션 편집기')
  const s=ko?54:61
  c.font=s+'px LFSemibold'
  label(sub,(W-c.measureText(sub).width)/2,627,s,white)
  track(756,735,i/17,true)
  c.restore()
}
function readEditor(id) {
  if(typeof id==='number'){
    if(fs.readSync(file,raw,0,size,size*id)!==size)throw Error('Short read at '+id)
  }else raw.set(fs.readFileSync(path.join(editor,id+'.rgba')))
  a.putImageData(image,0,0)
  return app
}
async function draw(no) {
  const index=cards.findIndex((v,i)=>no>=v[0]&&no<cards[i+1][0])
  const card=cards[index],id=card[1],i=no-card[0],n=cards[index+1][0]-card[0]
  const t=i/(n-1)
  c.resetTransform()
  c.clearRect(0,0,W,H)
  c.globalAlpha=1
  c.imageSmoothingQuality='high'
  if(id==='end'){endCard(i);return}
  if(id==='jump'||id==='walk'||id==='greet'){
    const [start,count]=id==='jump'?[0,72]:id==='walk'?[72,108]:[180,96]
    const frame=start+Math.round(t*(count-1))
    const still=await loadImage(path.join(unity,String(frame).padStart(4,'0')+'.png'))
    c.drawImage(still,0,0,W,H)
    if(id==='jump'){
      c.save()
      c.globalAlpha=smooth((n-i)/8)
      const g=c.createLinearGradient(0,0,823,0)
      g.addColorStop(0,'#040c20c8');g.addColorStop(.74,'#040c2055');g.addColorStop(1,'#040c2000')
      c.fillStyle=g;c.fillRect(0,0,823,H)
      logo(c,369,380,578)
      label(pick('3D animation for Unity','Unity용 3D 애니메이션'),86,505,48,white,'LFSemibold',579)
      track(100,577,i/13)
      label(pick('UNITY 6   /   PLAYBACK','UNITY 6   /   재생 화면'),243,586,25,mint)
      c.restore()
    }else if(id==='walk')caption(card,i,n)
    return
  }
  if(id.includes('-')){showPanel(card,i,n,readEditor(id==='08-model'&&i>=30?'12-local':id));return}
  const [start,count,x,y,zoom]={
    wave:[0,96,960,540,1],
    rig:[96,60,850,434,1.31],
    ik:[156,66,834,412,1.29],
    fx:[222,72,1080,445,1.09],
    preview:[294,72,960,540,1]
  }[id]
  const fraction=id==='ik'?clamp(i/65):t
  const frame=readEditor(start+Math.round(fraction*(count-1)))
  const k=zoom===1?1:zoom+.09*smooth(t)
  c.drawImage(frame,Math.min(0,Math.max(W-W*k,W*.5-x*k)),Math.min(0,Math.max(H-H*k,H*.5-y*k)),W*k,H*k)
  caption(card,i,n)
}

async function main(){
  fs.mkdirSync(out,{recursive:true})
  if(mode==='preview'){
    const sheet=createCanvas(4*544,3*306),ctx=sheet.getContext('2d')
    ctx.imageSmoothingQuality='high'
    for(let i=0;i<12;i++){
      await draw([30,128,184,282,330,412,488,540,620,691,771,879][i])
      ctx.drawImage(stage,(i%4)*544,Math.floor(i/4)*306,544,306)
    }
    fs.writeFileSync(path.join(out,'Cuts-'+lang+'.png'),sheet.toBuffer('image/png'))
    return
  }
  const mix='[1:a]asplit=2[one][two];[one]atrim=end=8.024,asetpts=PTS-STARTPTS[open];[two]atrim=start=4.004,asetpts=PTS-STARTPTS[refrain];[open][refrain]acrossfade=d=0.020:c1=tri:c2=tri,atrim=duration=30,afade=t=in:d=0.017,afade=t=out:st=29.38:d=0.62,volume=7dB,alimiter=limit=0.83:level=0:attack=4:release=65:latency=1,apad=whole_dur=30,atrim=duration=30[m]'
  const ff=spawn(process.env.FFMPEG||'ffmpeg',[
    '-hide_banner','-loglevel','error','-y','-f','rawvideo','-pixel_format','rgba','-video_size','1920x1080',
    '-framerate','30','-i','pipe:0','-i',wav,'-filter_complex',mix,'-map','0:v:0','-map','[m]',
    '-vf','scale=out_color_matrix=bt709:out_range=tv,format=yuv420p','-c:v','libx264','-preset','fast','-threads','8',
    '-b:v','20M','-minrate','20M','-maxrate','20M','-bufsize','40M','-x264-params','nal-hrd=cbr:force-cfr=1',
    '-g','60','-keyint_min','15','-profile:v','high','-level:v','4.2',
    '-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709',
    '-c:a','aac','-b:a','256k','-ar','48000','-ac','2','-t','30','-movflags','+faststart',
    '-metadata','title=LunaFlow | 3D animation for Unity 6',path.join(out,'LunaFlow-'+lang.toUpperCase()+'.mp4')
  ],{stdio:['pipe','ignore','inherit'],windowsHide:true})
  const done=once(ff,'close')
  try{
    for(let i=0;i<900;i++){
      await draw(i)
      if(!ff.stdin.write(stage.data()))await once(ff.stdin,'drain')
      if(i%75===0)console.log(lang,'frame',i)
    }
  }finally{ff.stdin.end()}
  const [code]=await done
  if(code!==0)throw Error('Encoding failed '+code)
  console.log('Rendered 900 frames',lang)
}
main().catch(e=>{console.error(e);process.exitCode=1}).finally(()=>fs.closeSync(file))
