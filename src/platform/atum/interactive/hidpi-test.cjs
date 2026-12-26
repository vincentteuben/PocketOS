// Exercise the actual separately compiled native HiDPI guest and RAITH.
// This is not a browser resize, pixel duplication, or physical iPad test.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {performance}=require('node:perf_hooks');
const {bootInteractive}=require('./host.js');
const W=1600,H=960,N=W*H;
const inputs=['burner.wasm','raith.img','pocketos.img'].map(n=>fs.readFileSync(path.join(process.argv[2],n)));
const files=new Map();
const devices={
    audio:{ready:()=>false,volume:()=>{},tone:()=>{},pcm:()=>false},
    storage:{ready:()=>true,read:p=>files.get(p),write:(p,b)=>{files.set(p,b.slice());return true;}},
    clock:{seconds:()=>12*3600+34*60+56},
};
assert.throws(()=>bootInteractive(...inputs,devices,1600,480),/Unsupported/);
assert.throws(()=>bootInteractive(...inputs,devices),/RAITH/);
const app=bootInteractive(...inputs,devices,W,H);
let ms=0;let frame;
const timings=[];
function tick(n=1,step=34){
    for(let i=0;i<n;++i){
        const t=performance.now();frame=app.frame(ms);timings.push(performance.now()-t);ms+=step;
    }
}
function exact(){
    const native=app.nativePixels();
    assert.equal(native.length,N);assert.equal(frame.length,N*2);
    for(let i=0;i<N;++i){
        if(frame[2*i]!==native[i]>>>8||frame[2*i+1] !== (native[i]&255))
            throw Error('HiDPI RGB565 mismatch '+i);
    }
}
function tap(x,y){app.touch(true,x,y);tick(2);app.touch(false,x,y);tick(3);settleTransition();}
function settleTransition(){
    for(let i=0;i<30&&app.transitionActive();i+=2)tick(2,34);
    assert.equal(app.transitionActive(),false,'HiDPI guest transition did not settle');
}
function launch(id){assert.ok(app.command('app launch '+id));tick(7,50);settleTransition();assert.equal(app.active(),id);exact();}
tick(60,100);assert.equal(app.active(),'LAUNCHER');assert.equal(app.count(),35);exact();
// XL profile first tile: side 144, gap 20, centered 9-column grid.
tap(144,140);assert.equal(app.active(),'TODO');
app.keyboardPresent(true);
tap(800,912);assert.ok(app.textFocus(),'HiDPI native coordinate hit text field');
assert.ok(app.textKey(72));assert.ok(app.textKey(73));tick(2);
assert.ok(app.textKey(257));tick(3);assert.equal(app.textFocus(),false);
assert.ok(files.get('apps/todo.dat').includes(72));exact();
launch('TIME');assert.equal(app.clockText(),'12:34:56');
launch('RIDDIM');
// RIDDIM preserves its 800x480 reference layout at exactly 2x.
const pad=()=>app.nativePixels()[320*W+380];
assert.equal(pad(),0xe75d);tap(380,340);exact();assert.equal(pad(),0x047f);
tap(380,340);exact();assert.equal(pad(),0xe75d);
tap(96,50);tick(10);settleTransition();assert.equal(app.active(),'LAUNCHER');exact();
const sorted=timings.sort((a,b)=>a-b);
console.log('Native 1600x960 HiDPI PASS | exact full RGB565 guest→RAITH | launcher→TODO touch/text | TIME | RIDDIM | median frame '+sorted[Math.floor(sorted.length/2)].toFixed(2)+' ms (host, not physical iPad)');
