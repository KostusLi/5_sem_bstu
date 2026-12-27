from pathlib import Path
from docx import Document
from docx.oxml.ns import qn
from pypdf import PdfReader
import shutil
p=Path('.report9')
doc=Document(p/'linked.docx')
bs={b.get(qn('w:name')) for b in doc._element.xpath('//w:bookmarkStart')}
links=doc._element.xpath('//w:hyperlink')
assert len(links)==11 and all(a.get(qn('w:anchor')) in bs for a in links)
r=PdfReader(p/'linked.pdf')
assert [r.get_page_number(a.get_object()['/Dest'][0].get_object())+1 for a in r.pages[1]['/Annots']]==[3,5,8,10,13,17,18,25,33,37,47]
assert len(r.pages)==50
assert Path('Лаб9_Хаткевич_отчет.docx').read_bytes()==(p/'priorlinks.docx').read_bytes()
for ext in ['docx','pdf']:
 dst=Path('Лаб9_Хаткевич_отчет.'+ext)
 shutil.copyfile(p/('linked.'+ext),dst)
 print(dst,dst.stat().st_size)
