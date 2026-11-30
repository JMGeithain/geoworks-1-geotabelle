#!/usr/bin/env python3
"""Local test-only DOSBox Staging/Xvfb runner and real framebuffer capture."""
from pathlib import Path
import argparse, ctypes as C, os, socket, subprocess, time, json
from PIL import Image

ROOT=Path(__file__).resolve().parents[2]
TOOLS=ROOT/'pm-backport/runtime-tools'
DB=TOOLS/'dosbox-staging-linux-x86_64-0.83.0-7b400/dosbox'
XV=TOOLS/'Xvfb-local'

class XImage(C.Structure):
    _fields_=[('width',C.c_int),('height',C.c_int),('xoffset',C.c_int),('format',C.c_int),('data',C.c_void_p),('byte_order',C.c_int),('bitmap_unit',C.c_int),('bitmap_bit_order',C.c_int),('bitmap_pad',C.c_int),('depth',C.c_int),('bytes_per_line',C.c_int),('bits_per_pixel',C.c_int),('red_mask',C.c_ulong),('green_mask',C.c_ulong),('blue_mask',C.c_ulong)]

class XKeyEvent(C.Structure):
    _fields_=[('type',C.c_int),('serial',C.c_ulong),('send_event',C.c_int),('display',C.c_void_p),('window',C.c_ulong),('root',C.c_ulong),('subwindow',C.c_ulong),('time',C.c_ulong),('x',C.c_int),('y',C.c_int),('x_root',C.c_int),('y_root',C.c_int),('state',C.c_uint),('keycode',C.c_uint),('same_screen',C.c_int)]

def api():
    x=C.CDLL('libX11.so.6')
    x.XOpenDisplay.argtypes=[C.c_char_p];x.XOpenDisplay.restype=C.c_void_p
    x.XDefaultRootWindow.argtypes=[C.c_void_p];x.XDefaultRootWindow.restype=C.c_ulong
    x.XGetImage.argtypes=[C.c_void_p,C.c_ulong,C.c_int,C.c_int,C.c_uint,C.c_uint,C.c_ulong,C.c_int];x.XGetImage.restype=C.POINTER(XImage)
    x.XDestroyImage.argtypes=[C.POINTER(XImage)]
    x.XQueryTree.argtypes=[C.c_void_p,C.c_ulong,C.POINTER(C.c_ulong),C.POINTER(C.c_ulong),C.POINTER(C.POINTER(C.c_ulong)),C.POINTER(C.c_uint)]
    x.XSetInputFocus.argtypes=[C.c_void_p,C.c_ulong,C.c_int,C.c_ulong]
    x.XWarpPointer.argtypes=[C.c_void_p,C.c_ulong,C.c_ulong,C.c_int,C.c_int,C.c_uint,C.c_uint,C.c_int,C.c_int]
    x.XKeysymToKeycode.argtypes=[C.c_void_p,C.c_ulong];x.XKeysymToKeycode.restype=C.c_uint
    x.XSendEvent.argtypes=[C.c_void_p,C.c_ulong,C.c_int,C.c_long,C.c_void_p]
    x.XFlush.argtypes=[C.c_void_p]
    x.XSync.argtypes=[C.c_void_p,C.c_int]
    x.XCloseDisplay.argtypes=[C.c_void_p]
    x.XFree.argtypes=[C.c_void_p]
    x.XTranslateCoordinates.argtypes=[C.c_void_p,C.c_ulong,C.c_ulong,C.c_int,C.c_int,C.POINTER(C.c_int),C.POINTER(C.c_int),C.POINTER(C.c_ulong)]
    x.XkbKeycodeToKeysym.argtypes=[C.c_void_p,C.c_uint,C.c_int,C.c_int];x.XkbKeycodeToKeysym.restype=C.c_ulong
    return x

def xtest():
    t=C.CDLL(str(ROOT/'spreadsheet/runtime/tools/usr/lib/x86_64-linux-gnu/libXtst.so.6'))
    t.XTestFakeMotionEvent.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int,C.c_ulong]
    t.XTestFakeRelativeMotionEvent.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_ulong]
    t.XTestFakeButtonEvent.argtypes=[C.c_void_p,C.c_uint,C.c_int,C.c_ulong]
    t.XTestFakeKeyEvent.argtypes=[C.c_void_p,C.c_uint,C.c_int,C.c_ulong]
    return t

def screenshot(x,d,r,p):
    im=x.XGetImage(d,r,0,0,1280,900,0xffffffff,2)
    if not im: raise RuntimeError('No X framebuffer')
    a=im.contents
    raw=C.string_at(a.data,a.bytes_per_line*a.height)
    Image.frombytes('RGB',(a.width,a.height),raw,'raw','BGRX',a.bytes_per_line,1).save(p)
    x.XDestroyImage(im)

def key(x,d,w,r,sym,ctrl=False,alt=False,shift=None):
    x.XSetInputFocus(d,w,1,0)
    kc=x.XKeysymToKeycode(d,sym)
    cc=x.XKeysymToKeycode(d,0xffe3)
    ac=x.XKeysymToKeycode(d,0xffe9)
    sc=x.XKeysymToKeycode(d,0xffe1)
    if shift is None:
        shift=x.XkbKeycodeToKeysym(d,kc,0,1)==sym and x.XkbKeycodeToKeysym(d,kc,0,0)!=sym
    def send(code,typ,state):
        e=XKeyEvent(typ,0,1,d,w,r,0,0,10,10,10,10,state,code,1)
        x.XSendEvent(d,w,1,1 if typ==2 else 2,C.byref(e));x.XFlush(d)
        time.sleep(.08)
    if ctrl:send(cc,2,0)
    if alt:send(ac,2,0)
    if shift:send(sc,2,0)
    mods=(4 if ctrl else 0)|(8 if alt else 0)|(1 if shift else 0)
    send(kc,2,mods);send(kc,3,mods)
    if ctrl:send(cc,3,4)
    if alt:send(ac,3,8)
    if shift:send(sc,3,1)

def click(x,d,w,r,cx,cy,count=1):
    x.XSetInputFocus(d,w,1,0);x.XWarpPointer(d,0,w,0,0,0,0,cx,cy);x.XFlush(d);time.sleep(.3)
    for _ in range(count):
        for typ,mask in ((4,4),(5,8)):
            e=XKeyEvent(typ,0,1,d,w,r,0,0,cx,cy,cx+128,cy+66,0,1,1)
            x.XSendEvent(d,w,1,mask,C.byref(e));x.XFlush(d);time.sleep(.08)
        time.sleep(.1)

def click_xtest(x,t,d,w,r,cx,cy,count=1):
    x.XSetInputFocus(d,w,1,0)
    rx=C.c_int();ry=C.c_int();child=C.c_ulong()
    x.XTranslateCoordinates(d,w,r,cx,cy,C.byref(rx),C.byref(ry),C.byref(child))
    t.XTestFakeMotionEvent(d,-1,rx.value,ry.value,0);x.XFlush(d);time.sleep(.4)
    for _ in range(count):
        t.XTestFakeButtonEvent(d,1,1,0);x.XFlush(d);time.sleep(.08)
        t.XTestFakeButtonEvent(d,1,0,0);x.XFlush(d);time.sleep(.14)

def text_input(x,d,w,r,text):
    shifted={v:k for k,v in zip("`1234567890-=[]\\;',./", "~!@#$%^&*()_+{}|:\"<>?")}
    for c in text:
        # Choose the physical US base key. XKeysymToKeycode may otherwise
        # choose an alternate direct-symbol key that SDL has no scan code for.
        if c in shifted:key(x,d,w,r,ord(shifted[c]),shift=True)
        elif 'A'<=c<='Z':key(x,d,w,r,ord(c.lower()),shift=True)
        else:key(x,d,w,r,0xff0d if c=='\n' else ord(c),shift=False)

def native_point(x,t,d,w,r,cx,cy):
    """Calibrated 1.x GENMOUSE placement for this 1:1 Staging test profile.

    Small repeated negative movements reliably home the guest pointer;
    a single huge event does not. The current GENMOUSE profile uses 1:1 X/Y.
    """
    x.XSetInputFocus(d,w,1,0)
    for _ in range(20):
        t.XTestFakeRelativeMotionEvent(d,-100,-100,0)
        x.XFlush(d);time.sleep(.1)
    t.XTestFakeRelativeMotionEvent(d,int(cx),int(cy),0)
    x.XFlush(d);time.sleep(.4)

def native_click(x,t,d,w,r,cx,cy,count=1):
    native_point(x,t,d,w,r,cx,cy)
    for _ in range(count):
        t.XTestFakeButtonEvent(d,1,1,0);x.XFlush(d);time.sleep(.08)
        t.XTestFakeButtonEvent(d,1,0,0);x.XFlush(d);time.sleep(.14)

def apply_actions(x,t,d,w,r,rt,actions,raw_capture=True):
    names={'enter':0xff0d,'esc':0xff1b,'tab':0xff09,'home':0xff50,'end':0xff57,'right':0xff53,'left':0xff51,'up':0xff52,'down':0xff54,'insert':0xff63,'f2':0xffbf,'f4':0xffc1,'backspace':0xff08,'delete':0xffff}
    for n,a in enumerate(actions):
        if 'wait' in a:time.sleep(float(a['wait']))
        if 'click' in a:click_xtest(x,t,d,w,r,*a['click'])
        if 'native_click' in a:native_click(x,t,d,w,r,*a['native_click'])
        if 'native_point' in a:native_point(x,t,d,w,r,*a['native_point'])
        if 'relative' in a:
            t.XTestFakeRelativeMotionEvent(d,*a['relative'],0);x.XFlush(d);time.sleep(.3)
        if 'button' in a:
            button,pressed=a['button'];t.XTestFakeButtonEvent(d,button,int(pressed),0);x.XFlush(d);time.sleep(.15)
        if 'text' in a:text_input(x,d,w,r,a['text'])
        if 'key' in a:
            name=a['key'];alt=False;ctrl=False;shift=False
            while True:
                prefix,separator,rest=name.partition('_')
                if not separator or prefix not in ('alt','ctrl','shift'):break
                alt=alt or prefix=='alt';ctrl=ctrl or prefix=='ctrl';shift=shift or prefix=='shift';name=rest
            sym=names.get(name,ord(name) if len(name)==1 else None)
            if sym is None:raise ValueError(name)
            key(x,d,w,r,sym,ctrl,alt,True if shift else None)
        if 'capture' in a:
            if raw_capture:key(x,d,w,r,0xffc2,True);time.sleep(.6)
            screenshot(x,d,r,rt/('action-%02d-%s.png'%(n,a['capture'])))
        time.sleep(float(a.get('delay',.2)))

def main():
    a=argparse.ArgumentParser();a.add_argument('runtime',type=Path);a.add_argument('--seconds',type=float,default=12);a.add_argument('--enter',action='store_true');a.add_argument('--keys',default='');a.add_argument('--click',default='');a.add_argument('--actions',type=Path);a.add_argument('--display-number',type=int,default=99);a.add_argument('--x11-capture-only',action='store_true');a.add_argument('--control-file',type=Path);a.add_argument('--control-timeout',type=float,default=55);args=a.parse_args()
    rt=args.runtime.resolve();rt.mkdir(exist_ok=True,parents=True)
    env=os.environ.copy();env['LD_LIBRARY_PATH']=str(TOOLS/'xvfb-root/usr/lib/x86_64-linux-gnu');env['TMPDIR']=str(rt)
    display_name='127.0.0.1:%d'%args.display_number
    xvlog=(rt/'xvfb.log').open('w')
    xv=subprocess.Popen([str(XV),':%d'%args.display_number,'-screen','0','1280x900x24','-ac','-nolock','-listen','tcp','-nolisten','unix','-nolisten','local','-xkbdir',str(TOOLS)],cwd=TOOLS,env=env,stdout=xvlog,stderr=xvlog)
    db=None;d=None;x=api()
    try:
        for _ in range(50):
            if xv.poll() is not None:raise RuntimeError('Xvfb failed: '+(rt/'xvfb.log').read_text())
            try:
                with socket.create_connection(('127.0.0.1',6000+args.display_number),timeout=.1):break
            except OSError:time.sleep(.1)
        d=x.XOpenDisplay(display_name.encode('ascii'))
        if not d:raise RuntimeError('No X display')
        env.update(DISPLAY=display_name,SDL_VIDEODRIVER='x11',SDL_AUDIODRIVER='dummy')
        log=(rt/'boot.log').open('w')
        dbcwd=rt if 'mount c "."' in (rt/'dosbox.conf').read_text() else DB.parent
        db=subprocess.Popen([str(DB),'--noprimaryconf','--nolocalconf','--conf',str(rt/'dosbox.conf')],cwd=dbcwd,env=env,stdout=log,stderr=log)
        time.sleep(args.seconds)
        r=x.XDefaultRootWindow(d)
        screenshot(x,d,r,rt/'screen-initial.png')
        root=C.c_ulong();parent=C.c_ulong();children=C.POINTER(C.c_ulong)();count=C.c_uint()
        x.XQueryTree(d,r,C.byref(root),C.byref(parent),C.byref(children),C.byref(count))
        wins=[children[i] for i in range(count.value)]
        print('windows',wins,'dosbox_exit',db.poll(),flush=True)
        x.XFree(children)
        if wins:
            w=wins[-1]
            if args.enter:
                key(x,d,w,r,0xff0d);time.sleep(3)
            if args.click:
                coords=[int(v) for v in args.click.split(',')]
                click(x,d,w,r,*coords);time.sleep(4)
            if args.actions:
                apply_actions(x,xtest(),d,w,r,rt,json.loads(args.actions.read_text()),not args.x11_capture_only)
            if args.control_file:
                offset=0; last_command=time.monotonic(); command_number=0
                while time.monotonic()-last_command < args.control_timeout:
                    if args.control_file.exists():
                        lines=args.control_file.read_text().splitlines()
                        if len(lines)>offset:
                            command=json.loads(lines[offset]);offset+=1;last_command=time.monotonic()
                            if isinstance(command,dict) and command.get('quit'):break
                            apply_actions(x,xtest(),d,w,r,rt,command,not args.x11_capture_only)
                            command_number+=1;print('control',command_number,'complete',flush=True)
                    time.sleep(.1)
            if not args.x11_capture_only:key(x,d,w,r,0xffc2,True);time.sleep(.5)
            names={'enter':0xff0d,'esc':0xff1b,'tab':0xff09,'home':0xff50,'end':0xff57,'right':0xff53,'left':0xff51,'up':0xff52,'down':0xff54,'insert':0xff63,'f2':0xffbf,'f4':0xffc1}
            for item in filter(None,args.keys.split(',')):
                if item.startswith('wait:'):
                    time.sleep(float(item.split(':')[1]));continue
                item,_,repeat=item.partition('*')
                alt=item.startswith('alt_');item=item[4:] if alt else item
                ctrl=item.startswith('ctrl_');item=item[5:] if ctrl else item
                sym=names.get(item,ord(item) if len(item)==1 else None)
                if sym is None:raise ValueError(item)
                for _ in range(int(repeat or '1')):key(x,d,w,r,sym,ctrl,alt)
                time.sleep(.2)
            if not args.x11_capture_only:key(x,d,w,r,0xffc2,True);time.sleep(2)
            screenshot(x,d,r,rt/'screen-final.png')
        print('screenshots',rt,flush=True)
    finally:
        if d:x.XCloseDisplay(d)
        if db and db.poll() is None:
            db.terminate()
            try:db.wait(timeout=3)
            except subprocess.TimeoutExpired:db.kill();db.wait(timeout=3)
        if xv.poll() is None:
            xv.terminate()
            try:xv.wait(timeout=3)
            except subprocess.TimeoutExpired:xv.kill();xv.wait(timeout=3)

if __name__=='__main__':main()
