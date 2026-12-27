from pathlib import Path
from docx import Document
from zipfile import ZipFile
from lxml import etree as et
from docx.oxml.ns import qn
import re,shutil
src=Path('Лаб9_Хаткевич_отчет.docx')
folder=Path('.report9')
shutil.copyfile(src,folder/'before_captions.docx')
with ZipFile(src) as z:
 root=et.fromstring(z.read('word/document.xml'))
 groups={}
 for p in root.find(qn('w:body')).findall(qn('w:p')):
  t=''.join(p.itertext()) if False else ''.join(n.text or '' for n in p.iter(qn('w:t')))
  if t.startswith('Листинг '):groups.setdefault(t.split()[1],[]).append((p,t))
 print([(g,len(v),v[-1][1]) for g,v in groups.items()])
 assert len(groups)==5
 for group in groups.values():
  for p,t in group[:-1]:p.getparent().remove(p)
  p,t=group[-1]
  nodes=list(p.iter(qn('w:t')))
  nodes[0].text=t.split(' (')[0]
  for n in nodes[1:]:n.text=''
 with ZipFile(folder/'revised.docx','w') as out:
  for m in z.infolist():out.writestr(m,et.tostring(root,encoding='UTF-8',xml_declaration=True,standalone=True) if m.filename=='word/document.xml' else z.read(m))

