from pathlib import Path
from PIL import Image
import subprocess,cairosvg,base64,re
subprocess.run(['gcc','source/center.c','-lm','-o','/tmp/ui7'],check=True)
for i in range(7):
 data=subprocess.check_output(['/tmp/ui7',str(i)]).decode()
 for j,name in enumerate(['word','city','vice','base','pedals','rim']+['nav'+str(k) for k in range(7)]):
  img=Image.open('source/rim.png' if name=='rim' else 'source/'+name+'.bmp')
  img.save('/tmp/art.png')
  data=data.replace('art%d.png'%j,'data:image/png;base64,'+base64.b64encode(Path('/tmp/art.png').read_bytes()).decode())
 data=data.replace('><</text>','>&lt;</text>')
 cairosvg.svg2png(bytestring=data.encode(),write_to='/tmp/page%d.png'%i)
