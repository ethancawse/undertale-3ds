"""Check game-over entry, SOUL placement, and the first two LCD publications.

Host framebuffer/pacer spies prove call order and held-picture invariants,
not a physical LCD refresh or a continuous console black-flash witness.
No product files, player settings, game data or GPU services are written.
"""
from pathlib import Path
import hashlib
import json
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gameoverscreen_host_fixture import ROOT, SOURCE, QUICK_ROOM, body, quick

DIAG = SOURCE.parent/'diag'

OUT = ROOT/'scratch/gameoverscreen-entry-sequence'
MUTANTS = {
    'shift': ('                x += go.dx;\n                y += go.dy;', '                /* shift omitted */'),
    'record': ('        go.frame = runner->frameCount;\n        go.flags = (go.flags & (GO_KEEP | GO_BACK_SETUP))',
               '        /* SOUL record age omitted */\n        go.flags = (go.flags & (GO_KEEP | GO_BACK_SETUP))'),
    'blank': ('    memset(spare, 0, 400u*240u*2u);', '    /* spare blank omitted */'),
    'show': ('    CtrScreens_pacerShow(GFX_TOP);', '    /* Top presentation omitted */'),
    'early': ('    go.flags = (go.flags & ~GO_ENTER) | GO_TOP_PENDING;',
              '    goRetireTop();\n    go.flags = (go.flags & ~GO_ENTER) | GO_TOP_PENDING;'),
    # The Top's retire waiting for its flip inside the entry's present (the held frame deathheart removed).
    'wait': ('    go.flags |= GO_TOP_RETIRING;',
             '    while (!CtrPacer_screenReady(GFX_TOP)) CtrScreens_pacerWaitShown(GFX_TOP, true);\n'
             '    gfxSetDoubleBuffering(GFX_TOP, false);\n    CtrScreens_moveConsoles(true);'),
    # The entry's present waiting after its transfer for the Bottom's flip (the other half of that held frame).
    'postwait': ('    C3D_FrameEnd(flags);\n}\n\n#ifdef CTRPORT_M0B\n// The composer',
                 '    C3D_FrameEnd(flags);\n    CtrGpu_waitIdle();\n'
                 '    while (!CtrPacer_screenReady(GFX_BOTTOM)) CtrScreens_pacerWaitShown(GFX_BOTTOM, true);\n'
                 '}\n\n#ifdef CTRPORT_M0B\n// The composer'),
}

PRELUDE = r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define nullptr NULL
#define GO_CODE
#define GO_LATE_CODE
#define GO_LATE_DATA
#define GO_SPLIT_DEATH 1 /* the composer's builds (CTRPORT_M0B): the death's move runs */
typedef uint8_t u8;
typedef uint32_t u32;
typedef struct {int tag;} DataWin;
typedef struct {int objectIndex; unsigned state;} Instance;
typedef struct {Instance* currentInstance;} VMContext;
typedef struct Renderer Renderer;
typedef struct {DataWin* dataWin; VMContext* vmContext; int frameCount,pendingRoom,currentRoomIndex; Renderer* renderer;} Runner;
struct Renderer {Runner* runner;};
typedef struct {Renderer base;bool displayDirty,bottomYielded;struct {bool shown;} dlg;} CtrRenderer;
typedef struct {float roomX0,roomY0,roomPerPx;} CtrBottomView;
enum {GFX_TOP,GFX_BOTTOM,GFX_LEFT=0,GSP_RGB565_OES=2,GSP_BGR8_OES=3};
static struct {DataWin* dw;uint16_t id[8];float shownX,shownY,dx,dy;int32_t frame;uint32_t display,flags;} go;
static uint8_t CtrScreens_game;
static bool CtrScreens_gameGiven,CtrScreens_onBottom;
static unsigned char topFront[400*240*2],topSpare[400*240*2],bottomFront[64],heldBottom[64];
static unsigned char bottomPages[2][64];
static bool ready[2],idle,belowRole,topDouble,drawBottom,bottomQueued;
static bool paintOn, consoleLocked;
static unsigned bottomBack;
// The Bottom's LCD register: the physical buffer it scans (pages at 0x20100000 and 0x20101000).
static u32 bottomScan;
static u32 phys(unsigned page){return 0x20100000u+page*0x1000u;}
static void goRetireTop(void);
static unsigned topShows,bottomShows,fineDraws,coarseDraws,chains,begins;
static float drawnX,drawnY;
static char order[128];static unsigned orderN;
#define CHECK(e) do {if(!(e)){fprintf(stderr,"line %d: %s\n",__LINE__,#e);exit(1);}}while(0)
static void event(char c){CHECK(orderN+1<sizeof(order));order[orderN++]=c;order[orderN]=0;}
static bool paintedTop(void){for(unsigned i=0;i<sizeof(topFront);i++)if(topFront[i]!=(paintOn&&i==7?0xff:0))return false;return true;}
static void CtrGpu_waitIdle(void){idle=true;event('I');}
static bool CtrPacer_screenReady(int s){return ready[s];}
static void CtrScreens_pacerWaitShown(int s,bool wait){
 CHECK(idle&&wait);
 if(s==GFX_BOTTOM&&bottomQueued){
  memcpy(bottomFront,bottomPages[bottomBack],sizeof(bottomFront));
  bottomScan=phys(bottomBack);bottomBack^=1;bottomShows++;bottomQueued=false;
 }
 ready[s]=true;event(s==GFX_TOP?'T':'B');
}
static void C3D_FrameEnd(u8 flags){
 CHECK(flags==0);
 if(drawBottom){
  memset(bottomPages[bottomBack],0xe4,sizeof(bottomFront));
  ready[1]=idle=false;bottomQueued=true;drawBottom=false;
 }
 event('X');
}
static void CtrLog_setConsoleEnabled(bool enabled){CHECK(!enabled);event('C');}
static void CtrLog_beginConsole(void){CHECK(!consoleLocked);consoleLocked=true;event('L');}
static void CtrLog_endConsole(void){CHECK(consoleLocked);consoleLocked=false;event('E');}
static u8* CtrPacer_backFramebuffer(int s,int eye){
 CHECK(eye==GFX_LEFT&&ready[s]);
 if(s==GFX_BOTTOM) return bottomPages[bottomBack];
 CHECK(topDouble);event('Q');return topSpare;
}
static u32 osConvertVirtToPhys(const void* p){
 for(unsigned i=0;i<2;i++)if(p==bottomPages[i])return phys(i);
 abort();
}
static void GSPGPU_ReadHWRegs(u32 regs,u32* out,unsigned n){CHECK(regs==0x400568u&&n==20);memset(out,0,n);out[0]=bottomScan;}
static void GSPGPU_FlushDataCache(void* p,unsigned n){CHECK(consoleLocked&&p==topSpare&&n==sizeof(topSpare));CHECK(topSpare[7]==(paintOn?0xff:0));event('F');}
static void CtrArgui_paintPrepared(void* p,unsigned s,bool packed){
 CHECK(consoleLocked&&p==topSpare&&s==GFX_TOP&&packed&&topDouble);
 for(unsigned i=0;i<sizeof(topSpare);i++)CHECK(topSpare[i]==0);
 if(paintOn)topSpare[7]=0xff;
}
static void CtrRenderer_bsLeave8(Renderer* r,bool whole){CHECK(!whole);event('S');}
static bool CtrLayout_gameoverRole(Renderer* r,bool below){CHECK(below);belowRole=true;event('R');return true;}
static void gfxSetScreenFormat(int s,int format){CHECK(ready[s]);CHECK(format==(s==GFX_TOP?GSP_RGB565_OES:GSP_BGR8_OES));event(s==GFX_TOP?'t':'b');}
static void gfxSetDoubleBuffering(int s,bool enabled){
 if(s==GFX_BOTTOM){CHECK(enabled);event('D');return;}
 topDouble=enabled;event(enabled?'A':'d');
}
static void CtrScreens_pacerShow(int s){
 CHECK(s==GFX_TOP&&belowRole&&idle&&ready[0]&&ready[1]&&consoleLocked);
 CHECK(bottomShows==1&&bottomFront[0]==0xe4);
 memcpy(topFront,topSpare,sizeof(topFront));topShows++;ready[0]=false;event('P');
}
static void CtrScreens_moveConsoles(bool below){CHECK(below);event('M');}
static void CtrPacer_setGameScreen(int s){CHECK(s==GFX_BOTTOM);event('G');}
static unsigned CtrRenderer_bsMoveGame(Renderer* r,bool below,unsigned d){CHECK(below&&d==0);event('V');return 0x123456u;}
static bool CtrLayout_bottomView(Runner* r,CtrBottomView* v){*v=(CtrBottomView){20,40,2};return true;}
static bool CtrLayout_bottomSeam(int32_t* seam,int32_t* lift){*seam=100;*lift=30;return true;}
static bool CtrLayout_targetsHeld(void){return true;}
static void CtrBattlesplit_gameoverReturn(Renderer* r){abort();}
static bool CtrScreens_gameBelow(void){return CtrScreens_game&&CtrScreens_gameGiven;}
static void __real_Runner_handlePendingRoomChange(Runner* r){CHECK(!memcmp(bottomFront,heldBottom,sizeof(heldBottom)));r->currentRoomIndex=r->pendingRoom;r->pendingRoom=-1;}
static void CtrLayout_chain18(Renderer* r){chains++;}
static void CtrDlgtop_begin(Renderer* r){begins++;}
static void goResolve(Runner* r){CHECK(go.dw==r->dataWin);}
static bool CtrLayout_autoUp(void){return false;} /* no battle move up: the player's Game screen as set */
#define SPRITE_ARGS Renderer* renderer,int32_t tpag,float x,float y,float ox,float oy,float sx,float sy,float angle,uint32_t color,float alpha
static void ctrDrawSprite(SPRITE_ARGS){drawnX=x;drawnY=y;fineDraws++;if(go.flags&1u)CHECK(belowRole);}
static void utkDrawSpriteBody(SPRITE_ARGS){drawnX=x;drawnY=y;coarseDraws++;CHECK(!(go.flags&1u));}
'''

MAIN = r'''
static void draw(bool coarse,Renderer* r,float x,float y){goDrawSprite(coarse,r,7,x,y,1,2,1,1,0,0xffffffu,1);}
// A vblank between presents: the queued Bottom flip lands and the transfer is long done.
static void vblankBottom(void){
 if(bottomQueued){memcpy(bottomFront,bottomPages[bottomBack],sizeof(bottomFront));bottomScan=phys(bottomBack);bottomBack^=1;bottomShows++;bottomQueued=false;}
 ready[1]=idle=true;
}
int main(void){
 for(unsigned overlay=0;overlay<2;overlay++)for(unsigned coarse=0;coarse<2;coarse++){
  paintOn=overlay;consoleLocked=false;
  DataWin dw={9};Instance inst={.objectIndex=1,.state=0xabcdef};VMContext vm={&inst};
  CtrRenderer r={0};Runner runner={.dataWin=&dw,.vmContext=&vm,.frameCount=100,.pendingRoom=-1,.currentRoomIndex=306,.renderer=&r.base};r.base.runner=&runner;
  memset(&go,0,sizeof(go));go.dw=&dw;go.frame=-4;
  CHECK(!CtrGameover_ownsBottom());
  for(unsigned i=0;i<8;i++)go.id[i]=(uint16_t)i;go.id[GO_ROOM]=310;
  CtrScreens_game=0;CtrScreens_gameGiven=false;CtrScreens_onBottom=false;
  memset(topFront,0xa2,sizeof(topFront));memset(topSpare,0xa1,sizeof(topSpare));
  memset(bottomFront,0x51,sizeof(bottomFront));memcpy(heldBottom,bottomFront,sizeof(heldBottom));
  topShows=bottomShows=fineDraws=coarseDraws=chains=begins=orderN=0;order[0]=0;
  ready[0]=ready[1]=idle=belowRole=topDouble=drawBottom=bottomQueued=false;bottomBack=0;bottomScan=phys(1);
  // The real predicate (CtrBattlesplit_gameoverOther and CtrM0b_touchShown as they stand): with no
  // composed Split on the screens and the stylus Off, the gate is closed (Original's game over, nothing staged).
  goSplitShown(false);CHECK(!CtrBattlesplit_gameoverOther());
  // G20 with button play (stylus Off, bsState.touch 0): the composed frame on the screens is the battle's, so its
  // SOUL is staged for the hand-off as the stylus's was.
  goSplitShown(true);CHECK(bsState.touch==0);
  draw(coarse,&r.base,120,220);
  CHECK(go.frame==100&&go.shownX==100&&go.shownY==240);
  CHECK(drawnX==120&&drawnY==220&&coarseDraws==coarse);
  CHECK(inst.objectIndex==1&&inst.state==0xabcdef);
  runner.pendingRoom=310;CtrGameover_pendingRoom(&runner);
  CHECK((go.flags&(GO_ACTIVE|GO_ENTER))==(GO_ACTIVE|GO_ENTER));
  CHECK(!CtrGameover_ownsBottom());
  CHECK(runner.currentRoomIndex==310&&topShows==0&&bottomShows==0);
  CHECK(!memcmp(bottomFront,heldBottom,sizeof(heldBottom)));
  CHECK(!strcmp(order,"C"));orderN=0;order[0]=0;
  runner.frameCount=101;CtrGameover_beginFrame(&r.base);
  CHECK(!strcmp(order,"ITBCSRbDGV"));
  CHECK(topShows==0&&bottomShows==0&&topFront[0]==0xa2);
  CHECK(!memcmp(bottomFront,heldBottom,sizeof(heldBottom)));
  CHECK((go.flags&GO_ACTIVE)&&(go.flags&GO_TOP_PENDING)&&!(go.flags&GO_ENTER));
  CHECK(CtrGameover_ownsBottom());
  CHECK(CtrScreens_onBottom&&CtrScreens_game==1&&CtrScreens_gameGiven);
  CHECK(go.display==0x123456u&&begins==1&&chains==0&&r.dlg.shown);
  inst.objectIndex=go.id[GO_DEFEATED];draw(coarse,&r.base,340,200);
  CHECK(drawnX==100&&drawnY==240&&go.dx==-240&&go.dy==40);
  CHECK(inst.objectIndex==go.id[GO_DEFEATED]&&inst.state==0xabcdef);
  // A skipped, dropped or transfer-free frame must keep both old scanouts.
  orderN=0;order[0]=0;
  C3D_FrameEnd(0);
  CtrGameover_frameEnd(0);
  CHECK(!strcmp(order,"XX")&&go.frame==(int32_t)phys(0));
  CHECK(topShows==0&&bottomShows==0&&topFront[0]==0xa2);
  CHECK(!memcmp(bottomFront,heldBottom,sizeof(heldBottom))&&(go.flags&GO_TOP_PENDING));

  // The first real Bottom frame goes with nothing waited for after its transfer, and the Top keeps its picture.
  orderN=0;order[0]=0;drawBottom=true;
  CtrGameover_frameEnd(0);
  CHECK(!strcmp(order,"X")&&topShows==0&&bottomShows==0&&topFront[0]==0xa2&&(go.flags&GO_TOP_PENDING));
  CHECK(CtrGameover_ownsBottom());
  // The next present finds the Bottom's LCD scanning that frame and retires the Top before its own transfer. Fine
  // draws: the flip landed at a vblank between the presents. Coarse: it was still pending at the present, which
  // waits for it first, as the pacer would.
  if(!coarse)vblankBottom();
  orderN=0;order[0]=0;
  CtrGameover_frameEnd(0);
  CHECK(!strcmp(order,coarse?"IBILAQFtPEX":"ILAQFtPEX"));
  CHECK(topShows==1&&bottomShows==1&&paintedTop()&&!(go.flags&GO_TOP_PENDING)&&(go.flags&GO_TOP_RETIRING));
  // A present before the Top's flip is shown leaves the retire as it is (no wait, no move).
  orderN=0;order[0]=0;
  CtrGameover_frameEnd(0);
  CHECK(!strcmp(order,"X")&&(go.flags&GO_TOP_RETIRING)&&topDouble);
  // Once it is shown, the next present moves the consoles onto it, single buffered, before its own transfer.
  ready[0]=true;orderN=0;order[0]=0;
  CtrGameover_frameEnd(0);
  CHECK(!strcmp(order,"LdMEX")&&!(go.flags&GO_TOP_RETIRING)&&!topDouble);
  CHECK(topShows==1&&bottomShows==1);
  runner.frameCount=120;CtrGameover_beginFrame(&r.base);draw(coarse,&r.base,340,200);
  CHECK(drawnX==100&&drawnY==240&&topShows==1&&bottomShows==1);
  runner.frameCount=159;CtrGameover_beginFrame(&r.base);inst.objectIndex=go.id[GO_SHARD];
  for(unsigned shard=0;shard<6;shard++){
   float x=340+(float)shard*3,y=200-(float)shard*5;
   draw(coarse,&r.base,x,y);CHECK(drawnX==x-240&&drawnY==y+40);
   CHECK(inst.objectIndex==go.id[GO_SHARD]&&inst.state==0xabcdef);
  }
  CHECK(fineDraws==(coarse?8u:9u)&&coarseDraws==coarse);
  CHECK(topShows==1&&bottomShows==1&&paintedTop()&&!consoleLocked);
  CHECK(bottomFront[0]==0xe4);
 }
 puts("entry/draw sequences PASS: fine + coarse; hold both, show Bottom before blanking Top, SOUL + six shards");return 0;
}
'''


# The game-over gate as the product compiles it in a CTRPORT_M0B build: z_battlesplit.c's CtrBattlesplit_gameoverOther
# and ctr_m0b.inc's CtrM0b_touchShown/CtrM0b_presented, with ctr_m0b_rule.h's touch publication (the M0bTouch state and
# m0bRuleTouchDrawn/Present). goSplitShown(composed) is one room draw and its present: a frame composed, drawn by
# backend 2 and presented whole, or one that was not.
PREDICATE_MUTANTS = {
    # The older predicate: the legacy armed bit (which has no writer) in place of the composed frame.
    'armed': ('    if (CtrM0b_touchShown()) return true;', '    if (bsState.armed) return true;'),
}


def predicate(mutant):
    split = (SOURCE/'z_battlesplit.c').read_text(encoding='utf-8')
    m0b = (DIAG/'ctr_m0b.inc').read_text(encoding='utf-8')
    rule = (DIAG/'ctr_m0b_rule.h').read_text(encoding='utf-8')
    other = body(split, 'CtrBattlesplit_gameoverOther')
    if mutant in PREDICATE_MUTANTS:
        before, after = PREDICATE_MUTANTS[mutant]
        assert other.count(before)==1, mutant
        other = other.replace(before, after)
    touch, = re.findall(r'(?ms)^typedef struct \{\n    ComposeTouchMap map\[2\]\[2\];.*?^\} M0bTouch;\nenum \{ M0B_TOUCH_NONE[^\n]*\n', rule)
    return ('\n#include "compose.h"\n#define CTRPORT_M0B 1\n#define GO_BS static\n#define M0B_CODE static\n#define M0B_RULE static\n'
            'static struct {int8_t touch; bool armed;} bsState;\n' + touch + 'static M0bTouch m0bTouchShown;\n'
            + body(rule, 'm0bRuleTouchDrawn') + '\n' + body(rule, 'm0bRuleTouchPresent') + '\n'
            + body(m0b, 'CtrM0b_presented') + '\n' + body(m0b, 'CtrM0b_touchShown') + '\n' + other + '\n'
            'static void goSplitShown(bool composed){\n'
            ' static ComposeFrame f;f.touch.count=1;\n'
            ' m0bRuleTouchDrawn(&m0bTouchShown,&f,composed);\n'
            ' CtrM0b_presented(composed);\n'
            ' m0bRuleTouchPresent(&m0bTouchShown,composed,false);\n'
            ' CHECK(CtrM0b_touchShown()==composed);\n'
            '}\n')


def fixture(source, mutant):
    # Mutants must compile and fail on the C behavioural checks.
    if mutant in MUTANTS:
        before, after = MUTANTS[mutant]
        assert source.count(before)==1, mutant
        source=source.replace(before,after)
    enums='\n'.join(re.findall(r'(?m)^enum \{ GO_[^\n]+',source))
    # frameEnd steps the hand-back (CtrGameover_backStep) under CTRPORT_M0B, declared just above it,
    # and pendingRoom asks CtrGameover_m0bRoom (the composed death's record; declared inside pendingRoom's body). The
    # declaration is taken from the source as written. Their bodies stay out (the hand-back and the record are outside
    # this sequence); the stand-ins prove the sequence leaves both without a state change: no GO_BACK at any present,
    # and m0bRoom never with no room to go to (goStopgapHand) and only where its real body returns at a gate or after
    # the legacy record's log line (the SOUL drawn within 2 frames: this sequence's draw at frame 100).
    # frameEnd also steps the composed map's room (goMapPresent, declared in the same block); its stand-in changes nothing
    # (test_gameoverscreen_composed drives the real one).
    back=re.findall(r'(?ms)^#ifdef CTRPORT_M0B\nvoid CtrGameover_backStep\(void\);\n.*?^#endif\n',source)
    assert len(back)==1, 'CtrGameover_backStep declaration'
    return PRELUDE+predicate(mutant)+enums+'\n'+back[0]+quick(source)+QUICK_ROOM+'\n'.join(body(source,name) for name in
        ('goSoulLatch', 'goDrawSprite', 'CtrGameover_prepare', 'goRetireTop', 'goRetireStep', 'goScans', 'goKeepStep', 'CtrGameover_frameEnd',
         'CtrGameover_beginFrame', 'CtrGameover_pendingRoom', 'CtrGameover_ownsBottom')) + \
        '\nvoid CtrGameover_backStep(void){CHECK((go.flags&GO_BACK)==0);}\n' + \
        'static bool goMapRoom(const Runner* runner,int32_t to){(void)runner;(void)to;return false;}\n' + \
        'static void goMapPresent(void){}\n' + \
        'void CtrGameover_m0bRoom(Runner* runner,int32_t to){CHECK(to!=-1&&(to!=go.id[GO_ROOM]||' \
        'to==runner->currentRoomIndex||go.dw!=runner->dataWin||(go.flags&GO_ACTIVE)||' \
        '(unsigned)(runner->frameCount-go.frame)<=2u));}\n' + MAIN


class EntrySequence(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        helper=(SOURCE/'ctr_gameoverscreen.inc').read_bytes()
        cls.source=helper.decode('utf-8').replace('\r\n','\n')
        cls.helper_sha256=hashlib.sha256(helper).hexdigest()
        cls.cc=shutil.which('gcc') or shutil.which('clang')
        assert cls.cc
        OUT.mkdir(parents=True,exist_ok=True)
        tmp = tempfile.TemporaryDirectory(dir=OUT)
        cls.addClassCleanup(tmp.cleanup)
        cls.build = Path(tmp.name)
        cls.receipts=[]

    @classmethod
    def tearDownClass(cls):
        save=dict(source_path=str(SOURCE/'ctr_gameoverscreen.inc'),helper_sha256=cls.helper_sha256,host_only=True,product_changes=0,arms=cls.receipts)
        (OUT/'results.json').write_text(json.dumps(save,indent=2)+'\n',encoding='utf-8')

    def check_arm(self, mutant=None):
        name=mutant or 'baseline';path=self.build/(name+'.c');path.write_text(fixture(self.source,mutant))
        exe=path.with_suffix('.exe')
        command=[self.cc,'-std=c11','-O2','-Wall','-Wextra','-Werror','-Wno-unused-parameter','-Wno-unused-function','-Wno-misleading-indentation',
                 '-I',str(ROOT/'engine/src/compose'),str(path),'-o',str(exe)]
        compile_result=subprocess.run(command,stdin=subprocess.DEVNULL,capture_output=True,text=True,timeout=25)
        (OUT/(name+'.compile.log')).write_text(compile_result.stdout+compile_result.stderr)
        self.assertEqual(compile_result.returncode,0,compile_result.stdout+compile_result.stderr)
        self.assertEqual(compile_result.stdout+compile_result.stderr,'')
        run=subprocess.run([str(exe)],stdin=subprocess.DEVNULL,capture_output=True,text=True,timeout=5)
        (OUT/(name+'.run.log')).write_text(run.stdout+run.stderr)
        self.receipts.append(dict(arm=name,compile_exit=compile_result.returncode,run_exit=run.returncode,stdout=run.stdout,stderr=run.stderr,source_sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
        self.assertEqual(run.returncode,1 if mutant else 0,(name,run.stdout,run.stderr))
        if mutant:
            expected = {'shift':'drawnX==100&&drawnY==240',
                        'record':'go.frame==100', 'blank':'topSpare[i]==0',
                        'show':'!strcmp(order,', 'early':'bottomShows==1&&bottomFront[0]==0xe4',
                        'wait':'!strcmp(order,coarse?"IBILAQFtPEX":"ILAQFtPEX")',
                        'postwait':'!strcmp(order,"XX")',
                        'armed':'go.frame==100'}[mutant]
            self.assertIn(expected,run.stderr,(name,run.stderr))

    def test_baseline(self): self.check_arm()
    def test_shard_shift_mutant_red(self): self.check_arm('shift')
    def test_soul_record_mutant_red(self): self.check_arm('record')
    def test_top_spare_blank_mutant_red(self): self.check_arm('blank')
    def test_top_presentation_mutant_red(self): self.check_arm('show')
    def test_top_before_first_bottom_mutant_red(self): self.check_arm('early')
    def test_top_retire_waits_mutant_red(self): self.check_arm('wait')
    def test_entry_waits_after_transfer_mutant_red(self): self.check_arm('postwait')
    def test_g20_button_play_death_armed_predicate_mutant_red(self): self.check_arm('armed')


if __name__=='__main__': unittest.main()
