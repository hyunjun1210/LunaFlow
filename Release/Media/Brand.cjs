// Original vector wordmark and orbital keyframe motifs. All sizes are in output pixels.
const path = require('node:path')
const {createCanvas, loadImage, GlobalFonts, ImageData} = require('@napi-rs/canvas')
const root = path.resolve(__dirname, '../..')
const asset = f => path.join(root, 'LunaFlow/Assets', f)
for (const [family, file] of [['LFRegular', 'Regular'], ['LFSemibold', 'SemiBold']]) {
  if (!GlobalFonts.registerFromPath(asset('Fonts/Pretendard-' + file + '.otf'), family)) throw Error('Missing ' + file)
}
const amber = '#ffb34e', mint = '#88f2dc', white = '#f9fcff'
function diamond(c, x, y, radius, color, border=0) {
  c.save()
  c.translate(x, y)
  c.rotate(Math.PI/4)
  const q = radius*.72
  if (border) {
    c.fillStyle = '#071525'
    c.fillRect(-q-border, -q-border, 2*(q+border), 2*(q+border))
  }
  c.fillStyle = color
  c.fillRect(-q,-q,q*2,q*2)
  c.restore()
}

function wordmark(c, cx, cy, width) {
  c.save()
  c.translate(cx, cy)
  c.scale(width/580, width/580)
  c.translate(-290,-57)
  c.transform(1,0,-.147,1,16,0)
  // L u n a
  c.strokeStyle = white
  c.lineWidth = 19
  c.lineJoin = 'round'
  c.lineCap = 'butt'
  c.beginPath()
  c.moveTo(12,12); c.lineTo(12,94); c.lineTo(67,94)
  c.moveTo(85,35); c.lineTo(85,74); c.bezierCurveTo(85,104,133,103,133,69); c.lineTo(133,35)
  c.moveTo(133,54); c.lineTo(133,103)
  c.moveTo(163,103); c.lineTo(163,35)
  c.moveTo(163,69); c.bezierCurveTo(163,35,211,34,211,64); c.lineTo(211,103)
  c.moveTo(294,35); c.lineTo(294,103)
  c.moveTo(293,69); c.ellipse(266,69,27,26,0,0,Math.PI*2)
  c.stroke()
  // F l o w
  c.strokeStyle = mint
  c.beginPath()
  c.moveTo(329,103); c.lineTo(329,21); c.lineTo(386,21)
  c.moveTo(330,58); c.lineTo(377,58)
  c.moveTo(403,12); c.lineTo(403,103)
  c.moveTo(486,69); c.ellipse(458,69,27,26,0,0,Math.PI*2)
  c.stroke()
  c.fillStyle = mint
  c.beginPath()
  for (const [i,p] of [[494,35],[514,35],[524,78],[537,35],[554,35],[567,78],[577,35],[597,35],[577,103],[558,103],[545,65],[533,103],[514,103]].entries())
    i ? c.lineTo(...p) : c.moveTo(...p)
  c.closePath()
  c.fill()
  c.restore()
}
function logo(c, x, y, width) {
  // Keep a predictable left/right safe area, even with the italic overhang.
  wordmark(c, x-width*.019, y, width*.956)
}
function glow(c, x, y, r, center, rim) {
  const g = c.createRadialGradient(x,y,0,x,y,r)
  g.addColorStop(0,center)
  g.addColorStop(1,rim)
  c.fillStyle = g
  c.fillRect(x-r,y-r,2*r,2*r)
}
function sky(c,w,h,focusX=.76,focusY=.39,seed=79,small=false) {
  const base = c.createLinearGradient(0,0,w,h*.4)
  base.addColorStop(0,'#10152c')
  base.addColorStop(.47,'#0c1b32')
  base.addColorStop(1,'#09445a')
  c.fillStyle=base;c.fillRect(0,0,w,h)
  glow(c,w*focusX,h*focusY,Math.min(w*.7,h*1.15),'#38c8d3ab','#10728300')
  glow(c,w*.16,h*1.13,h*.92,'#6159c57f','#29104f00')
  glow(c,w*.86,h*.08,h*.66,'#16afa338','#46228d00')
  const rand = () => (seed=seed*16807%2147483647) / 2147483647
  if (!small) {
    for (let i=0;i<Math.round(410*w/h);i++){
      const x=w*rand(),y=h*rand(),r=h*.0022*rand()**4
      if(r<h*.00027)continue
      c.fillStyle='rgba(207,250,255,'+(.14+.44*rand())+')'
      c.beginPath();c.arc(x,y,r,0,Math.PI*2);c.fill()
    }
  }
}
function horizon(c,w,h,level=.79) {
  c.save()
  c.translate(w*.22,h*level)
  c.rotate(-.07)
  const r=w*1.36
  const band = c.createRadialGradient(0,r,r-h*.22,0,r,r+h*.105)
  band.addColorStop(0,'#090e2180')
  band.addColorStop(.52,'#132838aa')
  band.addColorStop(.65,'#54eaed8c')
  band.addColorStop(.67,'#ebffff')
  band.addColorStop(.69,'#7dfbffde')
  band.addColorStop(.80,'#32c4e23a')
  band.addColorStop(1,'#32c4e200')
  c.fillStyle=band
  c.fillRect(-w*.5,-h*.15,w*1.6,h*2)
  const shade = c.createLinearGradient(0,0,0,h*.32)
  shade.addColorStop(0,'#22445e')
  shade.addColorStop(.33,'#101b35')
  shade.addColorStop(1,'#060c1f')
  c.fillStyle=shade
  c.beginPath();c.arc(0,r,r,0,Math.PI*2);c.fill()
  c.save()
  c.scale(1.45,.32)
  glow(c,0,0,h*.31,'#ffc47e9e','#ffad4100')
  c.restore()
  const lit=c.createLinearGradient(-w*.25,0,w*.55,0)
  lit.addColorStop(0,'#8dfaff00')
  lit.addColorStop(.31,'#ffecb3')
  lit.addColorStop(.78,'#a4ffff')
  lit.addColorStop(1,'#9affff00')
  c.lineWidth=h*.0032;c.strokeStyle=lit;c.stroke()
  c.restore()
}
function crescent(c,x,y,r) {
  c.save()
  glow(c,x,y,r*1.5,'#3c9fdc60','#2a67b200')
  // Two intersecting circles share their end points.
  c.translate(x,y);c.rotate(-.71)
  const color=c.createLinearGradient(-r,r*.6,r*.15,-r)
  color.addColorStop(0,'#a4fff1');color.addColorStop(1,'#96b0ff65')
  c.fillStyle=color
  const theta=Math.acos(.32)
  c.beginPath();c.arc(0,0,r,theta,Math.PI*2-theta)
  c.arc(.64*r,0,r,Math.PI+theta,Math.PI-theta,true)
  c.closePath();c.fill()
  c.restore()
}

function course(c,w,h,front,centerX=.71,centerY=.56,scale=1,rotation=-.245,offset=0) {
  c.save()
  c.translate(w*centerX,h*centerY)
  c.rotate(rotation)
  const rx=h*.57*scale,ry=h*.19*scale
  const a=front ? .10 : 1.1,b=front ? 1.10 : Math.PI*2+.10
  const track = c.createLinearGradient(-rx,0,rx,0)
  track.addColorStop(0,'#8df9e866')
  track.addColorStop(.57,'#8df9e810')
  track.addColorStop(1,'#8df9e8e0')
  c.strokeStyle=track
  c.lineWidth=h*.003
  c.beginPath();c.ellipse(0,0,rx,ry,0,a,b);c.stroke()
  if(!front) {
    c.strokeStyle='#bffaf428';c.lineWidth=h*.0013
    c.beginPath();c.ellipse(0,0,rx*1.045,ry*1.105,0,1.51,Math.PI*2+.3);c.stroke()
  }
  for (let t of [.58,1.1,2.42,2.86,3.71,4.26,5.4,6.08]){
    t+=offset
    if (t<a||t>=b) continue
    const x=rx*Math.cos(t),y=ry*Math.sin(t)
    const key=t<.99||Math.abs(t-2.86)<.08
    diamond(c,x,y,(key?.019:.011)*h,key?amber:mint,h*.003)
  }
  c.restore()
}
module.exports={createCanvas,loadImage,ImageData,asset,root,sky,horizon,crescent,course,glow,diamond,logo,mint,amber,white}
