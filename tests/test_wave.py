from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[1]
src=(root/'firmware/efr32fg22/js_fast.h').read_text().split('static void js_plane')[0]
test="""
#include <stdint.h>
#include <assert.h>
static int CS, n;
static unsigned char table[80];
static void cmd(unsigned reg){assert(reg>=32 && reg<=36);n=0;}
static void shift(unsigned byte){assert(n<80);table[n++]=byte;}
"""+src+"""
int main(void){
 for(int r=32;r<=36;r++){
   js_wave(r,0);
   unsigned l=r==34?128:r==35?64:0;
   assert(CS==1);
#ifdef JS0C1_WAVE
   assert(n==80);
#ifdef JS_CLEAN
   assert(table[1]==(r==34?0x66:r==35?0x99:0));
   assert(table[9]==table[1] && table[2]==2 && table[10]==4);
   assert(table[17]==l && table[18]==50);
   for(int i=24;i<80;i++)assert(!table[i]);
#else
   assert(table[1]==l && table[2]==32);
   for(int i=8;i<80;i++)assert(!table[i]);
#endif
#else
   assert(n==56);
   (void)l;
#endif
 }
}
"""
(root/'build').mkdir(exist_ok=True)
for panel in ([],['-DJS0C1_WAVE']):
 for clean in ([],['-DJS_CLEAN']):
  subprocess.run(['gcc','-Wall','-Werror','-x','c',*panel,*clean,'-','-o','build/test_wave'],cwd=root,input=test,text=True,check=True)
  subprocess.run(['build/test_wave'],cwd=root,check=True)
print('JS and JS0C1: quick and clean wave tables passed')
