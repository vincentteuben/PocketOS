package org.pocketos.nativeapp;

import android.app.Activity;
import android.os.Bundle;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;
import android.media.AudioRecord;
import android.media.MediaRecorder;
import android.Manifest;
import android.content.pm.PackageManager;
import android.view.Choreographer;
import android.view.MotionEvent;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.hardware.input.InputManager;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowManager;

public final class MainActivity extends Activity implements SurfaceHolder.Callback, Choreographer.FrameCallback {
    static { System.loadLibrary("pocketos"); }
    private native long create(Surface surface,int width,int height,String files);
    private static native void destroy(long handle);
    private static native void frame(long handle);
    private static native void touch(long handle,float x,float y,int width,int height,boolean down);
    private static native void redraw(long handle);
    private static native void suspendAudio(long handle);
    private static native void keyboardPresent(long handle,boolean present);
    private static native boolean textKey(long handle,int code);
    private InputManager inputManager;
    private void updateKeyboard(){
        if(handle==0)return;
        boolean present=false;
        for(int id:InputDevice.getDeviceIds()){
            InputDevice device=InputDevice.getDevice(id);
            if(device!=null&&!device.isVirtual()&&device.getKeyboardType()==InputDevice.KEYBOARD_TYPE_ALPHABETIC){present=true;break;}
        }
        keyboardPresent(handle,present);
    }
    private final InputManager.InputDeviceListener keyboardListener=new InputManager.InputDeviceListener(){
        public void onInputDeviceAdded(int id){updateKeyboard();}
        public void onInputDeviceChanged(int id){updateKeyboard();}
        public void onInputDeviceRemoved(int id){updateKeyboard();}
    };
    @Override public boolean dispatchKeyEvent(KeyEvent event){
        InputDevice device=event.getDevice();
        if(resumed&&handle!=0&&event.getAction()==KeyEvent.ACTION_DOWN&&device!=null&&!device.isVirtual()&&
           device.getKeyboardType()==InputDevice.KEYBOARD_TYPE_ALPHABETIC){
            int code;
            switch(event.getKeyCode()){
                case KeyEvent.KEYCODE_DEL:code=256;break;
                case KeyEvent.KEYCODE_ENTER:code=257;break;
                case KeyEvent.KEYCODE_ESCAPE:code=258;break;
                case KeyEvent.KEYCODE_DPAD_LEFT:code=259;break;
                case KeyEvent.KEYCODE_DPAD_RIGHT:code=260;break;
                case KeyEvent.KEYCODE_DPAD_UP:code=261;break;
                case KeyEvent.KEYCODE_DPAD_DOWN:code=262;break;
                default:code=event.getUnicodeChar();if(code<32||code>126)code=0;break;
            }
            if(code>=32&&code<=262&&textKey(handle,code))return true;
        }
        return super.dispatchKeyEvent(event);
    }
    private SurfaceView view;
    private AudioTrack tone, stream;
    private AudioRecord microphone;
    private int pcmVolume=70;
    // All calls run on the native Core/UI thread. AudioTrack and AudioRecord
    // use asynchronous device queues; neither pump blocks the UI.
    private void stopStream(){
        if(stream!=null){try{stream.release();}catch(RuntimeException ignored){}stream=null;}
    }
    private boolean streamPcm(boolean start){
        stopStream();
        if(!start)return true;
        if(!resumed)return false;
        pcmTransport.close();stopTone();
        try{
            int min=AudioTrack.getMinBufferSize(44100,AudioFormat.CHANNEL_OUT_STEREO,AudioFormat.ENCODING_PCM_16BIT);
            if(min<=0)return false;
            stream=new AudioTrack.Builder().setAudioAttributes(new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
                .setAudioFormat(new AudioFormat.Builder().setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                    .setSampleRate(44100).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
                .setTransferMode(AudioTrack.MODE_STREAM).setBufferSizeInBytes(Math.max(min,8192)).build();
            if(stream.getState()!=AudioTrack.STATE_INITIALIZED){stopStream();return false;}
            stream.setVolume(pcmVolume/100f);stream.play();return true;
        }catch(RuntimeException e){stopStream();return false;}
    }
    private int streamWrite(short[] pcm,int offset,int count){
        if(stream==null)return -1;
        try{return stream.write(pcm,offset,count,AudioTrack.WRITE_NON_BLOCKING);}
        catch(RuntimeException e){return -1;}
    }
    private void stopMicrophone(){
        if(microphone!=null){try{microphone.stop();}catch(RuntimeException ignored){}microphone.release();microphone=null;}
    }
    private boolean capturePcm(boolean start){
        stopMicrophone();
        if(!start)return true;
        if(!resumed)return false;
        if(checkSelfPermission(Manifest.permission.RECORD_AUDIO)!=PackageManager.PERMISSION_GRANTED){
            requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO},101);return false;
        }
        try{
            final int min=AudioRecord.getMinBufferSize(16000,AudioFormat.CHANNEL_IN_MONO,AudioFormat.ENCODING_PCM_16BIT);
            if(min<=0)return false;
            microphone=new AudioRecord(MediaRecorder.AudioSource.MIC,16000,AudioFormat.CHANNEL_IN_MONO,
                AudioFormat.ENCODING_PCM_16BIT,Math.max(min,8192));
            if(microphone.getState()!=AudioRecord.STATE_INITIALIZED){stopMicrophone();return false;}
            microphone.startRecording();
            if(microphone.getRecordingState()!=AudioRecord.RECORDSTATE_RECORDING){stopMicrophone();return false;}
            return true;
        }catch(RuntimeException e){stopMicrophone();return false;}
    }
    private int captureRead(short[] pcm){
        if(microphone==null)return -1;
        try{return microphone.read(pcm,0,pcm.length,AudioRecord.READ_NON_BLOCKING);}
        catch(RuntimeException e){return -1;}
    }
    private final PcmTransport pcmTransport=new PcmTransport();
    private boolean playPcm(short[] samples,int rate,int channels,int mode){
        if(mode==3){pcmTransport.stopLoop();return true;}
        if(stream!=null)return false;
        return resumed&&pcmTransport.submit(samples,rate,channels,mode);
    }
    private void setPcmVolume(int volume){pcmVolume=Math.max(0,Math.min(100,volume));pcmTransport.setVolume(volume);if(stream!=null)stream.setVolume(pcmVolume/100f);}
    private void stopTone() {
        if(tone!=null){try{tone.release();}catch(RuntimeException ignored){} tone=null;}
    }
    // Called synchronously by the native AUDIO service on the UI thread.
    // MODE_STATIC plays asynchronously, without sleeping or blocking Core.
    private boolean playTone(int hz,int ms,int volume) {
        if(stream!=null||!resumed||hz<=0||ms<=0||volume<=0)return false;
        stopTone();
        final int rate=24000;
        final int frames=Math.min(ms,2000)*rate/1000;
        if(frames<=0)return false;
        final short[] pcm=new short[frames];
        final double frequency=Math.min(hz,rate/2-1);
        for(int i=0;i<frames;i++){
            double envelope=Math.min(1.0,Math.min(i,frames-1-i)/120.0);
            pcm[i]=(short)(12000*envelope*Math.sin(2*Math.PI*frequency*i/rate));
        }
        try {
            tone=new AudioTrack.Builder().setAudioAttributes(new AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build())
                .setAudioFormat(new AudioFormat.Builder().setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                    .setSampleRate(rate).setChannelMask(AudioFormat.CHANNEL_OUT_MONO).build())
                .setTransferMode(AudioTrack.MODE_STATIC).setBufferSizeInBytes(frames*2).build();
            if(tone.getState()==AudioTrack.STATE_UNINITIALIZED||tone.write(pcm,0,frames)!=frames||
                tone.getState()!=AudioTrack.STATE_INITIALIZED){stopTone();return false;}
            tone.setVolume(Math.max(0,Math.min(100,volume))/100f);
            tone.play();return true;
        }catch(RuntimeException e){stopTone();android.util.Log.e("PocketOSNative","Tone playback failed",e);return false;}
    }
    private long handle;
    private boolean resumed, scheduled;
    private int pointer=-1, frameWidth, frameHeight;
    private void immersive() {
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN |
            View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE |
            View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        inputManager=(InputManager)getSystemService(INPUT_SERVICE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if(android.os.Build.VERSION.SDK_INT>=28){
            WindowManager.LayoutParams attrs=getWindow().getAttributes();
            attrs.layoutInDisplayCutoutMode=WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(attrs);
        }
        immersive();
        view=new SurfaceView(this);
        view.getHolder().addCallback(this);
        view.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,oright,ob)->{
            if(view.getHolder().getSurface().isValid())ensureCore(view.getHolder());
        });
        view.setOnTouchListener((v,e)->{
            if(handle==0)return true;
            int action=e.getActionMasked(), index=e.getActionIndex();
            if(action==MotionEvent.ACTION_DOWN)pointer=e.getPointerId(index);
            if(action==MotionEvent.ACTION_CANCEL ||
                ((action==MotionEvent.ACTION_UP || action==MotionEvent.ACTION_POINTER_UP) &&
                    e.getPointerId(index)==pointer)){
                releaseTouch();return true;
            }
            int i=e.findPointerIndex(pointer);
            if(i>=0)touch(handle,e.getX(i),e.getY(i),v.getWidth(),v.getHeight(),true);
            return true;
        });
        setContentView(view);
    }
    private void releaseTouch() {
        pointer=-1;
        if(handle!=0)touch(handle,0,0,1,1,false);
    }
    private void schedule() {
        if(resumed && handle!=0 && !scheduled){
            scheduled=true;Choreographer.getInstance().postFrameCallback(this);
        }
    }
    private void unschedule() {
        Choreographer.getInstance().removeFrameCallback(this);scheduled=false;
    }
    @Override public void doFrame(long time) {
        scheduled=false;
        if(resumed&&handle!=0){frame(handle);schedule();}
    }
    private void ensureCore(SurfaceHolder holder) {
        final int width=view.getWidth(),height=view.getHeight();
        if(width<=0||height<=0||!holder.getSurface().isValid())return;
        if(handle!=0 && (width!=frameWidth || height!=frameHeight)){
            unschedule();releaseTouch();pcmTransport.close();destroy(handle);handle=0;
        }
        if(handle==0){
            handle=create(holder.getSurface(),width,height,getFilesDir().getAbsolutePath());
            if(handle==0){android.util.Log.e("PocketOSNative","Native Core creation failed");finish();return;}
            frameWidth=width;frameHeight=height;updateKeyboard();
        }
        redraw(handle);schedule();
    }
    @Override public void surfaceCreated(SurfaceHolder holder) {ensureCore(holder);}
    @Override public void surfaceChanged(SurfaceHolder holder,int format,int width,int height) {ensureCore(holder);}
    @Override public void surfaceDestroyed(SurfaceHolder holder) {
        unschedule();releaseTouch();stopTone();pcmTransport.close();
        if(handle!=0){destroy(handle);handle=0;}
    }
    @Override protected void onResume(){super.onResume();resumed=true;if(inputManager!=null)inputManager.registerInputDeviceListener(keyboardListener,null);updateKeyboard();pcmTransport.setPaused(false);immersive();if(handle!=0)redraw(handle);schedule();}
    @Override protected void onPause(){resumed=false;if(inputManager!=null)inputManager.unregisterInputDeviceListener(keyboardListener);unschedule();releaseTouch();stopTone();pcmTransport.setPaused(true);if(handle!=0)suspendAudio(handle);super.onPause();}
    @Override public void onWindowFocusChanged(boolean focus){super.onWindowFocusChanged(focus);if(focus)immersive();else releaseTouch();}
}
