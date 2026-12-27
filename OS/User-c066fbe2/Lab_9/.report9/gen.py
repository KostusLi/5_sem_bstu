from docx import Document
from docx.shared import Pt,Mm
from docx.enum.text import WD_TAB_ALIGNMENT,WD_TAB_LEADER
from docx.oxml import OxmlElement as E
from docx.oxml.ns import qn
from pathlib import Path as P
from PIL import Image
import re, math,sys
base=P('.report9')
d=Document(base/'original.docx')
d.paragraphs[3].runs[-1].text='9'
p=d.paragraphs[-1]._p;p.getparent().remove(p)
sec=d.sections[0];sec.header_distance=Mm(10);sec.different_first_page_header_footer=True
def el(k,**attr):
 e=E('w:'+k)
 for a,b in attr.items():e.set(qn('w:'+a),str(b))
 return e
def fmt(p,t='',align=3,ind=12.5,bef=0,aft=0,br=False,bold=False,sz=14):
 p.alignment=align;f=p.paragraph_format;f.first_line_indent=Mm(ind);f.space_before=Pt(bef);f.space_after=Pt(aft);f.line_spacing=1.;f.page_break_before=br;f.widow_control=True
 if t:
  r=p.add_run(t);r.bold=bold;r.font.name='Times New Roman';r.font.size=Pt(sz)
 return p
def para(*a,**kw):return fmt(d.add_paragraph(),*a,**kw)
def field(p,s,default):
 r=p.add_run();r._r.append(el('fldChar',fldCharType='begin'));i=el('instrText');i.text=' '+s+' ';r._r.append(i);r._r.append(el('fldChar',fldCharType='separate'));r.add_text(str(default));r._r.append(el('fldChar',fldCharType='end'))
h=fmt(sec.header.paragraphs[0],'',2,0);h.style='Normal';field(h,'PAGE',2)
titles=['1 Сведения о файле и вывод его содержимого','2 Обработка списка студентов','3 Мониторинг каталога','4 Асинхронное копирование файлов','5 Мини-фильтр файловой системы','Вывод']
apps=['Lab-09a','Lab-09b','Lab-09c','Lab-09-async','Lab-09-mf']
letters='АБВГД'
titles += ['Приложение '+a+' - Исходный код '+n for a,n in zip(letters,apps)]
para('Содержание',1,0,aft=18,br=True,bold=True)
for i,t in enumerate(titles):
 p=para(t,0,0,aft=5);p.paragraph_format.tab_stops.add_tab_stop(Mm(164.7),WD_TAB_ALIGNMENT.RIGHT,WD_TAB_LEADER.DOTS)
 p.add_run('\t');field(p,'PAGEREF part'+str(i)+' \\h',i+3)
def head(i):
 p=para(titles[i],1 if i>=5 else 0,0 if i>=5 else 12.5,aft=18,br=True,bold=True)
 p._p.get_or_add_pPr().append(el('outlineLvl',val=0))
 p._p.insert(1,el('bookmarkStart',id=100+i,name='part'+str(i)));p._p.append(el('bookmarkEnd',id=100+i))
def body(t,br=False):return para(t,br=br)
files={int(p.name[:2]):p for p in P('Screenshots').glob('*/*.png') if 'original' not in p.name}
def pic(i,width,box=None,bef=14):
 f=files[i];w,h=Image.open(f).size
 l,t,r,b=box or (0,0,w,h)
 p=para('',1,0,bef=bef);p.paragraph_format.keep_with_next=True
 sh=p.add_run().add_picture(str(f),width=Pt(width),height=Pt(width*(b-t)/(r-l)))
 if box:
  fill=sh._inline.graphic.graphicData.pic.blipFill
  crop=E('a:srcRect')
  for k,x in zip('ltrb',[l/w,t/h,1-r/w,1-b/h]):crop.set(k,str(round(x*100000)))
  fill.insert(1,crop)
def cap(t):para('Рисунок '+t,1,0,bef=9,aft=14)
def fig(i,w,t,box=None):pic(i,w,box);cap(t)
def duo(a,b,x,y,t):
 p=para('',1,0,bef=14)
 for i,w in [(a,x),(b,y)]:
  if i==b:p.add_run('   ')
  p.add_run().add_picture(str(files[i]),width=Pt(w))
 cap(t)
head(0)
body('Цель работы - изучить средства ввода и вывода Windows для работы с файлами и каталогами, асинхронного копирования данных и регистрации файловых операций.')
body('Приложение Lab-09a получает путь к файлу из командной строки. Функция PrintInfo определяет имя, размер и тип файла, время создания, последнего доступа и изменения. Функция PrintText выводит содержимое текстового файла. Исходный код приведен в приложении А.')
body('На рисунке 1.1 представлены сведения о файле text.txt и его содержимое.')
fig(1,465,'1.1 - Сведения о файле text.txt и вывод текста')
body('Размер файла составляет 140 байт. При переводе размера в КиБ и МиБ используются степени числа 1024, в КБ и МБ - степени числа 1000. Функция GetFileType определила файл как дисковый.')
body('Для проверки обработки двоичных данных приложению передан собственный исполняемый файл. Результат приведен на рисунке 1.2.',True)
fig(2,350,'1.2 - Определение типа исполняемого файла')
body('Функция GetBinaryTypeA определила Lab-09a.exe как 64-разрядное приложение Windows. Вывод двоичных данных пропущен. Проверка аргументов командной строки представлена на рисунке 1.3.')
fig(3,415,'1.3 - Проверка аргументов и доступности файла')
body('При неверном числе аргументов программа выводит формат запуска. Для отсутствующего файла получен код 2.')
head(1)
body('Приложение Lab-09b открывает текстовый файл со списком студентов и выполняет операции со строками через консольное меню. Дескриптор и буферы данных хранятся в глобальных переменных. Исходный код приведен в приложении Б.')
body('На рисунке 2.1 показаны дескрипторы до открытия файла.')
fig(4,341,'2.1 - Дескрипторы процесса до открытия файла')
body('Функция OpenFile открывает существующий файл students.txt и выделяет память для чтения. Функция PrintRows выводит пронумерованные строки списка (рисунок 2.2).')
fig(5,354,'2.2 - Открытие файла и вывод списка студентов')
body('Исходный файл содержит три записи. Нумерация строк начинается с единицы.')
body('После открытия файла в Process Explorer появился дескриптор типа File с путем к students.txt (рисунок 2.3).',True)
fig(6,360,'2.3 - Дескриптор открытого файла students.txt')
body('Функция AddRow вставляет запись в начало списка при позиции 0, в конец при позиции -1 и перед указанной строкой при положительной позиции. На рисунке 2.4 показана вставка трех записей.')
fig(7,181,'2.4 - Вставка строк в позиции 0, -1 и 3')
body('После вставки число записей увеличилось с трех до шести. Третью позицию заняла запись «Орлов Павел Романович».')
body('Функции PrintRow и RemRow выводят и удаляют строки по заданной позиции. После удаления крайних строк осталось четыре записи (рисунок 2.5).',True)
duo(8,9,130,137,'2.5 - Вывод и удаление крайних строк')
body('Проверка входных данных представлена на рисунке 2.6.')
duo(10,11,88,111,'2.6 - Проверка ввода и закрытие файла')
body('Функция CloseFile освобождает память и закрывает дескриптор файла (рисунок 2.7).')
fig(12,300,'2.7 - Дескрипторы процесса после закрытия файла')
body('Дескриптор students.txt в списке отсутствует.')
head(2)
body('Приложение Lab-09c получает путь к каталогу из командной строки. Функции FindFirstFileW и FindNextFileW перечисляют объекты первого уровня. Исходный код приведен в приложении В.')
body('На рисунке 3.1 показано содержимое каталога Watch.')
fig(13,465,'3.1 - Содержимое каталога Watch')
body('Функция ReadDirectoryChangesW отслеживает изменения имен, атрибутов, размера, времени создания, доступа и записи, а также параметров безопасности. На рисунке 3.2 показано создание файла и каталога.')
def pair(i,x,y,t):
 w,h=Image.open(files[i]).size
 pic(i,457,(x,76,w,h));pic(i,y,(0,122,235,h),4);cap(t)
pair(14,960,160,'3.2 - Создание new.txt и NewFolder')
body('Запись текста в new.txt вызвала уведомление об изменении файла. Для каталога NewFolder получено уведомление о создании.')
body('Изменение содержимого file1.txt, установка и снятие атрибута «Только чтение» у file2.txt показаны на рисунке 3.3.',True)
pic(15,449,(959,0,1745,163));pic(15,145,(0,0,235,62),3);cap('3.3 - Изменение содержимого и атрибутов файлов')
body('При переименовании программа получает старое и новое имена объекта. На рисунке 3.4 приведены результаты переименования и удаления файла и каталога.')
pic(16,183,(0,0,235,85));pic(17,183,(0,21,235,64),4);cap('3.4 - Переименование и удаление объектов')
body('Проверка пути к каталогу представлена на рисунке 3.5.')
fig(18,450,'3.5 - Проверка аргументов приложения Lab-09c')
body('Программа различает отсутствие аргумента, несуществующий каталог и путь к обычному файлу.')
head(3)
body('Приложение Lab-09-async копирует файлы между каталогами с помощью Overlapped I/O. Пути к источнику и приемнику задаются в командной строке. При отсутствии каталога назначения программа создает его. Исходный код приведен в приложении Г.')
body('Для копирования подготовлено восемь файлов по 512 МиБ. Состав исходного каталога представлен на рисунке 4.1.')
fig(19,400,'4.1 - Файлы исходного каталога Source')
body('Рабочий поток обслуживает до четырех файлов одновременно. Для каждого файла выделены буфер размером 64 КиБ, структура OVERLAPPED и событие завершения операции. Основной поток обновляет индикатор выполнения (рисунок 4.2).')
fig(20,465,'4.2 - Одновременное копирование четырех файлов',(0,78,945,215))
body('При достижении 53,9 % программа завершила копирование четырех файлов и одновременно обрабатывала еще четыре.')
body('Результат копирования представлен на рисунке 4.3. Суммарный размер восьми файлов в каталоге Destination составил 4 294 967 296 байт.',True)
fig(21,425,'4.3 - Содержимое каталога Destination')
body('При нажатии Ctrl+C программа прекращает запуск новых операций чтения и завершает текущую запись. На рисунке 4.4 показано состояние каталога Interrupted после остановки.')
fig(22,425,'4.4 - Сохранение частично скопированных файлов')
body('При остановке на отметке 47,3 % сохранены четыре файла общим размером 2 029 846 528 байт.')
body('При проверке параметров запуска рассмотрены отсутствие аргументов, несуществующий источник, совпадение каталогов и передача имени файла вместо каталога назначения (рисунок 4.5).',True)
fig(23,465,'4.5 - Проверка путей к источнику и приемнику')
body('При недопустимых параметрах копирование не начинается. Результаты проверки корректного запуска и прерывания приведены в таблице 4.1.')
para('Таблица 4.1 - Результаты копирования файлов',0,0,bef=14,aft=4)
def table(rows,widths):
 tab=d.add_table(rows=len(rows),cols=len(widths));tab.autofit=False
 for col,w in zip(tab.columns,widths):col.width=Mm(w)
 borders=el('tblBorders')
 for edge in ['top','left','bottom','right','insideH','insideV']:borders.append(el(edge,val='single',sz=4,color='000000'))
 tab._tbl.tblPr.append(borders)
 for i,row in enumerate(rows):
  for j,t in enumerate(row):
   c=tab.cell(i,j);c.width=Mm(widths[j]);c.vertical_alignment=1
   fmt(c.paragraphs[0],t,0 if j==0 else 1,0,4,4)
 return tab
table([['Режим','Завершено файлов','Записано, байт','Выполнено, %'],['Полное копирование','8','4 294 967 296','100,0'],['Остановка по Ctrl+C','0','2 029 846 528','47,3']],[45,34,47,39])
para('Контрольные суммы SHA-256 совпали для всех восьми пар исходных и полностью скопированных файлов.',bef=14)
head(4)
body('Мини-фильтр Lab09mf регистрирует файловые операции в каталоге C:\\Users\\User-c066fbe2\\Lab09Test. Драйвер разработан на языке C с использованием Windows Driver Kit. Исходный код приведен в приложении Д.')
body('Результат сборки для x64 представлен на рисунке 5.1.')
fig(24,425,'5.1 - Сборка драйвера Lab09mf.sys')
body('Для загрузки в тестовой системе Windows 10 файл драйвера подписан с помощью SignTool. Подписание и состав каталога передачи показаны на рисунке 5.2.')
fig(25,456,'5.2 - Тестовая подпись драйвера',(0,0,1083,298))
body('Проверка подписи в Windows 10 показана на рисунке 5.3.')
fig(27,456,'5.3 - Проверка подписи Lab09mf.sys',(0,205,1007,331))
body('Статус Valid подтверждает действительность подписи.')
body('Драйвер зарегистрирован как служба файловой системы с запуском по требованию и зависимостью от диспетчера фильтров FltMgr. Параметры службы приведены на рисунке 5.4.',True)
fig(28,328,'5.4 - Параметры службы Lab09mf')
body('Команда fltmc load загружает мини-фильтр, а fltmc attach подключает его к тому C. Результат подключения показан на рисунке 5.5.')
fig(29,430,'5.5 - Подключение мини-фильтра к тому C')
body('На томе C зарегистрирован один экземпляр Lab09mf Instance с высотой 370030.')
body('Обработчик IRP_MJ_CREATE регистрирует создание нового файла. При IRP_MJ_CLEANUP драйвер проверяет признаки ожидающего удаления. На рисунке 5.6 показано содержимое тестового каталога до и после удаления файлов.',True)
fig(30,308,'5.6 - Удаление трех файлов из каталога Lab09Test',(0,164,527,657))
body('В журнале «Система» записи источника Lab09mf содержат время события, тип операции и имя файла (рисунок 5.7).')
fig(32,408,'5.7 - Записи о создании файлов в системном журнале',(0,0,541,137))
body('Для файлов test1.txt, test2.txt и test3.txt зарегистрированы операции CREATE в 17:06:16, 17:06:21 и 17:06:25 соответственно. Идентификатор события равен 9.')
body('Для завершения работы экземпляр мини-фильтра отсоединен от тома C командой fltmc detach. Драйвер выгружен командой fltmc unload. Список загруженных фильтров приведен на рисунке 5.8.',True)
fig(33,361,'5.8 - Список фильтров после выгрузки Lab09mf')
body('После выгрузки Lab09mf отсутствует в списке фильтров. Удаление службы и проверка ее состояния показаны на рисунке 5.9.')
fig(34,322,'5.9 - Удаление службы Lab09mf')
body('Запрос состояния службы после удаления вернул код 1060. Служба Lab09mf в системе отсутствует.')
head(5)
body('Средствами WinAPI получены атрибуты файлов и реализованы операции чтения, вставки и удаления строк. В Process Explorer прослежено изменение состава дескрипторов при открытии и закрытии файла.')
body('С помощью ReadDirectoryChangesW зарегистрированы создание, изменение, переименование и удаление объектов каталога.')
body('Асинхронное копирование блоками по 64 КиБ обеспечило одновременную обработку четырех файлов. При полном копировании восьми файлов объемом 4 ГиБ контрольные суммы исходных файлов и копий совпали. При прерывании сохранены записанные части файлов.')
body('Мини-фильтр Lab09mf подключен к тому NTFS. В системном журнале зарегистрированы имена созданных файлов и время выполнения операций. После завершения проверки мини-фильтр выгружен, служба удалена.')
def wrap(s):
 out=[]
 for l in s.expandtabs(4).splitlines():
  if not l.strip():continue
  l=l.rstrip()
  while len(l)>62:
   pos=[m.start() for m in re.finditer(' ',l) if m.start()<=62 and l[:m.start()].strip() and l[:m.start()].count('"')%2==0]
   if not pos:break
   a=pos[-1];out.append(l[:a]);l='    '+l[a+1:].lstrip()
  out.append(l)
 return out
def blocks(lines):
 n=math.ceil((len(lines)+4)/46)
 for j in range(n):
  k=n-j
  if k==1:yield lines;break
  a=(len(lines)-(4 if not j else 0))//k
  opts=range(max(a-5,len(lines)-(k-1)*46),min(a+5,42 if not j else 46)+1)
  def rate(x):
   return abs(a-x)+(9 if lines[x].strip() in ('{','}','else') or lines[x-1].endswith(('{',',')) else 0)-(4 if lines[x-1]=='}' else 0)
  x=min(opts,key=rate)
  yield lines[:x];lines=lines[x:]
for i,(letter,app) in enumerate(zip(letters,apps)):
 head(i+6)
 src=next(f for f in (P('Lab_9')/app).iterdir() if f.suffix in ('.cpp','.c'))
 content=src.read_text(encoding='utf-8-sig')
 lines=wrap(content)
 assert re.sub(r'\s','',content)==re.sub(r'\s','',''.join(lines))
 print(app,len(lines),max(map(len,lines)))
 parts=list(blocks(lines))
 for j,part in enumerate(parts):
  if j:
   p=para('',0,0,br=True);p.paragraph_format.line_spacing=Pt(1)
  tab=table([['']],[165]);cell=tab.cell(0,0)
  p=fmt(cell.paragraphs[0],'',0,0,4,4)
  p.paragraph_format.widow_control=False;p.paragraph_format.line_spacing=Pt(14)
  r=p.add_run('\n'.join(part));r.font.name='Courier New';r.font.size=Pt(12);r.bold=False;r._r.get_or_add_rPr().append(el('noProof'))
  sfx=' (окончание)' if j==len(parts)-1 else (' (продолжение)' if j else '')
  para('Листинг '+letter+'.1 - '+src.name+sfx,1,0,bef=9)
d.core_properties.title='Лабораторная работа №9. Управление вводом/выводом'
d.core_properties.author='Хаткевич К. В.'
d.save(base/'report.docx')

