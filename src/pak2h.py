# where the second city store will lie on the disc (eboot/mkiso.py puts it right behind the original)
import os
n=os.path.getsize('../model/GAME2.PAK') if os.path.exists('../model/GAME2.PAK') else 0; l=os.path.getsize('../original/ctw.iso')//2048
open('pak2.h','w').write('#define PAK2_SIZE 0x%x\n#define PAK2_PATH "disc0:/sce_lbn0x%x_size0x%x"\n'%(n,l,n))
