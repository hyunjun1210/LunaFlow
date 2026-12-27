// Usage: node StoreArt.cjs <Blender renders> <output folder>
const fs=require('node:fs')
const path=require('node:path')
const {createCanvas, loadImage, asset, sky, horizon, crescent, course, glow, logo}=require('./Brand.cjs')
const [art, out]=process.argv.slice(2)
if(!art||!out)throw Error('Supply the Blender render directory and a new output directory')
const robot={}
function render(file,w,h,paint,aa=2){
  const master=createCanvas(w*aa,h*aa), c=master.getContext('2d')
  c.scale(aa,aa)
  paint(c,w,h)
  const canvas=createCanvas(w,h), result=canvas.getContext('2d')
  result.imageSmoothingQuality='high'
  result.drawImage(master,0,0,w,h)
  const target=path.join(out,file)
  fs.mkdirSync(path.dirname(target),{recursive:true})
  fs.writeFileSync(target, canvas.toBuffer(file.endsWith('.jpg')?'image/jpeg':'image/png',96))
  console.log(file,w,h)
  return canvas
}
function figure(c,style,x,y,size,angle=0){
  const offset={wave:.565,jump:.495,walk:.504,salute:.55}[style]
  c.save();c.translate(x,y);c.rotate(angle)
  c.imageSmoothingQuality='high'
  c.drawImage(robot[style],-offset*size,0,size,size)
  c.restore()
}
function capsule({pose,vertical=false,small=false}){
  return (c,w,h)=>{
    const cx=vertical ? .50 : small ? .818 : pose==='jump' ? .752 : .773
    sky(c,w,h,cx,vertical?.49:.32,77,small)
    horizon(c,w,h,vertical?.8:small?.86:.82)
    if(!small&&!vertical) {
      crescent(c,w*.156,h*.225,h*.077)
      glow(c,w*.34,h*.2,h*.17,'#54a9d421','#098dba00')
    }
    if(vertical){
      crescent(c,w*.151,h*.32,w*.09)
      course(c,w,h,false,.5,.63,.85,-.31)
      figure(c,pose,w*.50,h*.218,h*.75,.012)
      course(c,w,h,true,.5,.63,.85,-.31)
      logo(c,w*.5,h*.144,w*.9)
    }else if(small){
      figure(c,pose,w*cx,-h*.02,h*1.96,-.06)
      logo(c,w*.337,h*.49,w*.615)
    }else{
      const scale=Math.min(1.58,w/h*.69)
      course(c,w,h,false,cx-.028,.64,.95,-.38)
      figure(c,pose,w*cx,-h*.01,h*scale,pose==='jump'?-.03:-.035)
      course(c,w,h,true,cx-.028,.64,.95,-.38)
      logo(c,w*.28,h*.483,w*.47)
    }
  }
}
async function main(){
  for(const style of ['wave','jump','walk','salute'])robot[style]=await loadImage(path.join(art,style+'.png'))
  const icon=await loadImage(asset('Icon/LunaFlow-1024.png'))
  const store={}
  store.head=render('Store/Header_920x430.png',920,430,capsule({pose:'jump'}))
  store.main=render('Store/Main_1232x706.png',1232,706,capsule({pose:'wave'}))
  store.small=render('Store/Small_462x174.png',462,174,capsule({pose:'jump',small:true}),3)
  store.vert=render('Store/Vertical_748x896.png',748,896,capsule({pose:'jump',vertical:true}))
  render('Store/Background_1438x810.png',1438,810,(c,w,h)=>{
    sky(c,w,h,.87,.65,130)
    horizon(c,w,h,.78)
    c.fillStyle='rgba(6,13,30,.55)';c.fillRect(0,0,w,h)
  },1)
  render('Library/Header_920x430.png',920,430,capsule({pose:'walk'}))
  render('Library/Capsule_600x900.png',600,900,capsule({pose:'wave',vertical:true}))
  store.hero=render('Library/Hero_3840x1240.png',3840,1240,(c,w,h)=>{
    sky(c,w,h,.55,.52,69)
    horizon(c,w,h,.79)
    crescent(c,w*.775,h*.41,h*.135)
    course(c,w,h,false,.535,.716,1.18,-.23)
    figure(c,'wave',w*.532,h*.238,h*1.08)
    course(c,w,h,true,.535,.716,1.18,-.23)
  },1)
  store.logo=render('Library/Logo_1280x228.png',1280,228,(c,w,h)=>logo(c,w*.5,h*.49,w*.996))
  render('Icons/App_184x184.jpg',184,184,(c,w,h)=>{
    c.fillStyle='#101629';c.fillRect(0,0,w,h);c.drawImage(icon,0,0,w,h)
  })
  fs.mkdirSync(path.join(out,'Icons'),{recursive:true})
  fs.copyFileSync(asset('Icon/LunaFlow-256.png'),path.join(out,'Icons/Shortcut_256x256.png'))
  fs.copyFileSync(asset('Icon/LunaFlow.ico'),path.join(out,'Icons/LunaFlow.ico'))
  render('Social/Share_1600x900.png',1600,900,capsule({pose:'wave'}))
  render('Review/Artwork.png',1504,1150,c=>{
    c.fillStyle='#121822'; c.fillRect(0,0,1504,1150)
    c.drawImage(store.head,16,16)
    c.drawImage(store.vert,952,16,536,642)
    c.drawImage(store.small,16,462)
    c.drawImage(store.small,522,485,184,69)
    c.drawImage(store.small,755,497,120,45)
    c.drawImage(store.hero,16,674,1472,475)
  },1)
}
main().catch(e=>{console.error(e);process.exitCode=1})
