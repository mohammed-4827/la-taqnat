"""Rebuild evidence tables. Requires Python 3.10+, Pillow and the two sibling runtime ZIPs."""
from pathlib import Path
from hashlib import sha256
from zipfile import ZipFile, ZIP_STORED
import json, csv, math, re
from statistics import median
from PIL import Image, ImageChops

if not __debug__:
    raise SystemExit("Run with assertions enabled")
q = Path(__file__).resolve().parent
root = q.parent
raw = q/'addendum-final-results'
old = q/'baseline'
arches = ['x64','x86']
lines = []
def say(s=''):
    lines.append(s)
def table(head, rows):
    say()
    for row in [head, ['---']*len(head), *rows]:
        say('| '+' | '.join(map(str,row))+' |')
    say()
def sha(p):
    return sha256(p.read_bytes()).hexdigest()
def txt(p):
    return p.read_text(encoding='utf-8-sig')
def data(name):
    return json.loads(txt(q/name))
def get(p):
    return list(csv.reader(txt(p).splitlines()))
def one(pattern, folder=raw):
    p, = folder.glob(pattern)
    return p
def save(name, head, records):
    with (q/name).open('w',encoding='utf-8-sig',newline='') as output:
        w=csv.writer(output)
        w.writerow(head.split())
        w.writerows(records)
def mb(n):
    return f'{int(n)/1000000:.3f}'
def byarch(name,a):
    r,=[r for r in data(name) if r['architecture']==a]
    return r
def identical(f,g):
    with Image.open(f) as first, Image.open(g) as second:
        assert first.size==second.size
        assert ImageChops.difference(first.convert('RGB'),second.convert('RGB')).getbbox() is None, (f,g)
def ext(a,s):
    return txt(q/f'{s}-{a}.txt')
say('# لا تقنط | نتائج تحسين الأداء واختبارات ويندوز')
say('12 ديسمبر 2026 بتوقيت القاهرة. Windows 10 Pro 22H2 x64، المعالج i5-6300U بأربعة معالجات منطقية. شغّلت x86 عبر WOW64. جميع المقادير بالميغابايت العشري، 1 MB يعادل مليون بايت.')
say()
say('## التحسينات وما تم قياسه')
say('أعدت استخدام تنسيق كتابة واحد في DirectWrite، وأجّلت تحميل خطوط GDI الاحتياطية إلى وقت الحاجة، وقلّلت نسخ الإعدادات الكبيرة في مسار التذكير. يحتفظ البرنامج ببكسلات الخلفية المحجّمة فقط ضمن حد 512 KiB لإعادة استخدامها، ويرسم نص الذكر من جديد. عُدّل تسليم نتائج الصور بين الخيوط وتحرير ذاكرة قراءة السجل الفاشلة.')
end=[]; network=0; before=after=0; artifact=[]
for a in arches:
    pkg=root.parent/'La-Taqnat-delivery'/f'La-Taqnat-Performance-{a}.zip'
    packed,security,art=[byarch(f,a) for f in ('addendum-packed-runtime.json','addendum-security.json','artwork-delivery-check.json')]
    assert all(r['zip_sha256'].lower()==sha(pkg) for r in (packed,security,art))
    digest=packed['exe_sha256']
    assert [r['sha256'].lower() for r in data('clean-builds-addendum.json') if r['architecture']==a]==[digest]*2
    assert packed['ots_valid_exit']==0 and packed['ots_invalid_exit']!=0 and len(packed['starts'])==2
    assert art['byte_identical']==art['stored_without_zip_compression']==52
    assert security['defender_exit']==0 and 'found no threats' in ext(a,'addendum-defender')
    with ZipFile(pkg) as z:
        assert z.testzip() is None and len(z.namelist())==len(security['files'])==78
        for f in security['files']:
            member='La-Taqnat/'+f['path'].replace(chr(92),'/')
            assert sha256(z.read(member)).hexdigest()==f['sha256'].lower()
            if '/artwork/' in member:
                assert z.getinfo(member).compress_type==ZIP_STORED
        assert sha256(z.read('La-Taqnat/LaTaqnat.exe')).hexdigest()==digest
    for exe in security['executables']:
        assert not set(x.lower() for x in exe['imports']) & {'wininet.dll','winhttp.dll','ws2_32.dll','wsock32.dll','urlmon.dll'}
        assert all(s in str(exe['flags']) for s in ['DYNAMIC_BASE','NX_COMPAT'])
    for p in raw.glob(f'{a}-*.csv'):
        if p.name.endswith('-events.csv'): continue
        assert txt(p.with_suffix('.sha256')).strip().lower()==digest,p
    artifact.append([a,sha(pkg),digest])
    for k,s in [('dialog','1216 native dialog checks, 0 failures'),('dialog','244, failures: 0'),('delayed','6 delayed-art checks, 0 failures'),('storage','PASS 1189 assertions'),('exchange-from','PASS 30 assertions'),('registry','PASS 4118 assertions')]:
        assert s in ext(a,k),(a,k)
    assert ext(a,'lifecycle').count('PASS')==11
    assert len(ext(a,'addendum-analysis').splitlines())==2
    assert len(list((q/'screens'/a).glob('layout-*.bmp')))==6
    assert '24 secondary launches' in txt(one(a+'-burst*.csv')) and 'Unchanged INI' in txt(one(a+'-burst*.csv'))
    frames=list(raw.glob(a+'-frame*.csv'))+[one(a+'-fallback-*-o0.csv')]
    assert len(frames)==3
    for p in frames:
        rows=get(p)
        assert len(rows)==2 and all('dwellAlpha=255' in r and ' focusRetained=1' in r and ' foregroundPopup=0' in r for r in rows)
        identical(p.with_suffix('.bmp'),p.with_name(p.stem+'-repeat.bmp'))
        identical(p.with_suffix('.bmp'),old/p.with_suffix('.bmp').name)
    assert txt(one(a+'-fallback-*-events.csv')).count(',fallback')==2
    for o in (0,1):
        p=one(f'{a}-endurance-*-o{o}.csv')
        rows=get(p)
        prev=get(old/p.name)
        assert len(rows)==106 and rows[-2]==['clean_exit','0'] and rows[-1]==prev[-1] and 'Unchanged INI' in rows[-1][0]
        assert [int(float(r[6])) for r in rows if r[4:5]==['after_close']]==list(range(10,1001,10))
        assert rows[-5][4]=='settled' and rows[-3][2:6]==['0']*4
        assert len({tuple(r[16:20]) for r in rows[:-4]})==1
        network+=int(rows[-3][1])
        b,c = [float(x[-5][7]) for x in (prev,rows)]
        before+=b; after+=c
        end.append([a,o,b,c,f'{100*(b-c)/b:.1f}%',round(float(prev[-5][5])/1000,2),round(float(rows[-5][5])/1000,2),mb(prev[-4][2]),mb(rows[-4][2]),mb(rows[-4][3]),mb(rows[-4][4]),'/'.join(rows[-5][11:14])])
say('## أربع جولات ضغط متطابقة في المهام')
say('كل جولة عرضت وأغلقت 1000 إشعار يدويًا وفتحت وألغت الإعدادات 100 مرة في عملية واحدة. بقيت نافذة الإشعار نفسها وملف الإعدادات كما هو، وانتهت العمليات الأربع برمز صفر. يتضمن زمن الجولة انتظار استقرار لثلاث ثوانٍ. قياس CPU تراكمي للعملية، ويشمل البدء. العمود 0 أو 1 هو قيمة overlay.')
table(['النسخة','overlay','CPU سابق ms','CPU حالي ms','توفير CPU','الزمن السابق ث','الزمن الحالي ث','ذروة خاصة سابقة','ذروة خاصة حالية','ذروة مقيمة كلية','ذروة خاصة ملتزم بها','Handles/GDI/USER عند الاستقرار'],end)
say(f'انخفض وقت المعالج من {before/1000:.3f} إلى {after/1000:.3f} ثانية، أي {100*(1-after/before):.1f}%. مدة تنفيذ الجولات على الساعة لم تتحسن عمومًا. زادت بعض قمم الذاكرة مع التخزين المؤقت. المرجع هو سجلات الإصدار السابق من الجهاز نفسه في baseline. تختلف أعمال الخلفية بين التجربتين.')
say()
say(f'لم تُرصد نقاط TCP أو UDP بإصداري IP في {network} عينة للعملية ومجموعتها أثناء هذه الجولات. لا يظهر استيراد مباشر للمكتبات الشائعة WinHTTP أو WinINet أو Winsock أو URLMon في التطبيق أو مساعد الخطوط. منع ويندوز تتبع ETW لأحداث الشبكة والجدولة برمز 5 كما يبيّن trace.txt. قد تفوت العينات نشاطًا قصيرًا أو نشاطًا تنفذه خدمات النظام. لم تُقَس الطاقة بالواط أو الجول.')

say()
say('## الذاكرة ومعالجة الصور')
phases=[]
for a in arches:
    stress=get(one(a+'-stress*.csv'))
    assert len(stress)==12 and float(stress[-1][6])==120
    imports=get(one(a+'-imports*.csv'))
    assert len(imports)==24 and all(r[4]=='retained' for r in imports[1::2])
    samples=get(one(a+'-scheduled-memory*.csv'))
    for key in ('tray','scheduled_visible','settings_visible','after_close','import'):
        subset=[r for r in imports[::2] if r[0]==key] if key=='import' else [r for r in samples if r[0]==key]
        col=3 if key=='import' else 2
        phases.append([a,key,len(subset)]+[mb(max(int(r[c]) for r in subset)) for c in range(col,col+3)])
table(['النسخة','المرحلة','عدد الصفوف','ذروة مقيمة خاصة','ذروة مقيمة كلية','ذروة خاصة ملتزم بها'],phases)
say('تتضمن الذاكرة المقيمة الكلية صفحات مشتركة. هذه قمم العينات وليست حدودًا قصوى مضمونة. كل صف import يلخص استيراد صورة PNG بأربعة ملايين بكسل ثم JPEG مع التبديل بين الخانات الثلاث وإلغاء المسودة. لم تتغير بكسلات RGB بين العرض الأول والثاني أو مقابل المرجع في ست حالات تضم الخلفية المحددة والحالة الاحتياطية. بقي التركيز في مربع التحرير وكانت قيمة الشفافية أثناء الثبات 255.')
say()
say('## حمل المعالج خلال عرض الإشعار')
cycles=[]; stats=[]
for a in arches:
    files=sorted(raw.glob(a+'-*cycle-*.csv'))
    assert len(files)==21,(a,len(files))
    for p in files:
        items=get(p)
        kind='cold' if '-cold-' in p.name else 'first' if '-first-' in p.name else 'short' if '-d1-' in p.name else 'normal'
        assert len(items)==(1 if kind=='first' else 12),p
        for i,r in enumerate(items):
            assert int(r[3])==i and int(r[7])==4 and abs(float(r[6])-float(r[5])*25/float(r[4]))<.00002
            cycles.append([a,kind,p.name,*r[3:]])
    for kind in ['normal','first','short','cold']:
        rows=[r for r in cycles if r[0]==a and r[1]==kind]
        pct=sorted(float(r[6]) for r in rows)
        assert len(pct)==dict(normal=120,first=8,short=24,cold=12)[kind]
        previous=[float(r[6]) for p in files if (old/p.name).exists() and p.name in {x[2] for x in rows} for r in get(old/p.name)]
        same=[float(r[6]) for r in rows if (old/r[2]).exists()]
        assert len(previous)==len(same)
        stats.append([a,kind,len(rows),round(sum(float(r[5]) for r in rows)*25/sum(float(r[4]) for r in rows),4),
                      round(median(pct),4),round(pct[math.ceil(.95*len(pct))-1],4),round(max(pct),4),
                      sum(v>.3 for v in pct),f'{sum(v>.3 for v in previous)} → {sum(v>.3 for v in same)} / {len(same)}',
                      round(max(float(r[8]) for r in rows),3)])
save('cycles.csv','arch group file cycle wall_ms cpu_ms pct logical_cpus peak_pct peak_window_ms',cycles)
table(['النسخة','النوع','الدورات','المتوسط الموزون %','الوسيط %','P95 %','الأقصى %','فوق 0.3%','تجاوزات المتطابق سابقًا ← حاليًا / العدد','أقصى عينة قصيرة %'],stats)
say('normal تعني عرضًا ثلاث ثوانٍ بحركات 0 و1 و2 مع خلفية، أو حركتي 0 و2 مع النص فقط. أضفنا الحركة 1 في هذه الجولة، لذا المقارنة مع الإصدار السابق تشمل فقط الأسماء المتطابقة. first أول إشعار بعد الجاهزية في عملية جديدة، وshort عرض ثانية واحدة، وcold يحمّل الدورة الأولى كل وقت معالج بدء التشغيل. لا تضم المقارنة إعادات الانتقاء أو تجارب pilot. عينة القمة تقارب 100 مللي ثانية. قُسم وقت العملية على زمن الدورة وأربعة معالجات منطقية. دقة المحاسبة في السجلات تقارب 15.625 مللي ثانية، لذا قد تسجل دورة صفرًا مع حدوث عمل فعلي.')
say()
say('## الخمول الفعلي')
idle=[]
for a in arches:
    for state in ['paused','enabled']:
        p=one(a+'-idle-'+state+'-*.csv')
        rows=get(p)
        assert [int(r[1]) for r in rows]==list(range(61)),p
        seconds=(float(rows[-1][2])-float(rows[0][2]))/1000
        assert seconds>=899
        def delta(i):
            return int(rows[-1][i])-int(rows[0][i])
        idle.append([a,state,round(seconds,1),delta(3)/10000,delta(4),delta(10),mb(max(int(r[5]) for r in get(old/p.name))),
                     *[mb(max(int(r[c]) for r in rows)) for c in (5,6,7)]])
table(['النسخة','الحالة','ثوانٍ','وقت CPU ms','فرق عداد الدورات','عمليات كتابة','خاصة سابقة','خاصة حالية','مقيمة كلية','خاصة ملتزم بها'],idle)
say('حالة paused بعد بدء التشغيل والإيقاف، وenabled بعد إشعار وفتح الإعدادات ثم إغلاقها مع ضبط موعد بعيد. لكل حالة عملية منفصلة و61 عينة على امتداد 15 دقيقة. الذاكرة المعروضة هي ذروة العينات. تشغيل حمل منخفض وغياب الكتابة لا يعنيان انعدام استهلاك الطاقة.')

say()
say('## المواعيد تحت الضغط والاستئناف')
times=[]; details=[]
for a in arches:
    for mode in ['deadlines','loaded','shipped','pause15']:
        p=one(a+'-'+mode+'*-events.csv')
        obs=p.with_name(p.name.replace('-events',''))
        rows=get(p)
        n=10 if mode in ('deadlines','loaded') else 1
        offset=3 if mode=='pause15' else 0
        if offset:
            assert [r[0] for r in rows[:offset]]==['armed','armed','pause']
            assert int(rows[offset][1])-int(rows[2][1])>=900000
            assert 'scheduled display resumed' in txt(obs)
        else:
            seen=get(obs)
            assert len(seen)==n
        events=rows[offset:]
        assert [r[0] for r in events]==['armed']+['wake','readable','hidden']*n
        start=int(events[0][2])
        assert start-int(events[0][1])=={'shipped':110000,'pause15':5000}.get(mode,60000)
        group=[]
        for i in range(n):
            due=start+i*60000
            triplet=events[1+3*i:4+3*i]
            assert all(int(r[2])==due for r in triplet)
            w,r,h=[int(t[1]) for t in triplet]
            assert due<=w<=r<h
            assert triplet[1][3]==('text' if mode=='shipped' else 'art')
            if not offset:
                assert int(seen[i][0])==i+1 and due<=int(seen[i][1])<int(seen[i][2])
            row=[a,mode,i+1,due,w-due,r-due,h-r,triplet[1][3]]
            details.append(row)
            group.append(row)
        cpu=re.search(r'([\d.]+)%',txt(obs.with_suffix('.stderr')))[1]+'%' if mode=='loaded' else '—'
        times.append([a,mode,n,cpu,max(t[4] for t in group),median(t[5] for t in group),max(t[5] for t in group),min(t[6] for t in group),max(t[6] for t in group)])
save('deadlines.csv','arch mode iteration due_ms wake_lag_ms readable_lag_ms readable_to_hidden_ms content',details)
table(['النسخة','الجولة','عدد','حمل الجهاز','أقصى تأخر الاستيقاظ ms','وسيط تأخر القراءة ms','أقصى تأخر القراءة ms','أدنى قراءة حتى الإخفاء ms','أقصى قراءة حتى الإخفاء ms'],times)
say('لكل نسخة 10 مواعيد بفاصل 60 ثانية مع اختبارات أخرى متزامنة دون حمل مصطنع، ثم 10 مواعيد خلال تشغيل أربعة خيوط حسابية إجمالاً للنسختين. سجّلت ساعة ويندوز الرتيبة التوقيت. يشمل تأخر وصول النص للحالة المقروءة حركة الدخول، وقد تختلف الحركة ومدة الثبات بين الجولات. يقيس shipped ملف الإعدادات المرفق كما هو بفاصل 110 ثوانٍ، ويقيس pause15 إيقافًا فعليًا لمدة 15 دقيقة ثم جدولة موعد بعد خمس ثوانٍ. لم يُختصر الزمن في هذه الاختبارات.')
say()
say('## وظائف التطبيق وسلامة الحزم')
say('لكل نسخة سجّل اختبار الحوار 1216 تحققًا وسجّل قسم الصور والجدولة 244 تحققًا وسجل تأخر الصور 6 تحققات. شمل ذلك 100 جولة بين اللغتين، النص المختلط، تحرير الأذكار وحدود التكرار، الخطوط السبعة، الصور الخاصة، المعاينة والمحاذاة وتغيير المقاس والحركة. توجد لقطات لتخطيطات اللغتين عند 96 و144 و192 DPI في screens، وتمت محاكاة الكثافات الأعلى داخل الاختبار.')
say()
say('نفّذ اختبار التخزين 1189 تحققًا لكل نسخة، منها استرداد الحالة وإعادة المحاولة بعد 120 إخفاقًا متعمدًا موزعة على الكتابة والاستبدال والسجل. وشملت الاختبارات 4118 تحققًا لمسارات السجل، و30 تحققًا في كل اتجاه لنقل النسخ الاحتياطية بين المعماريتين، و11 سيناريو لدورة التشغيل لكل نسخة. مُررت رسائل النظام بمحاكاة داخلية. أضيفت لكل نسخة جولة ضغط منفصلة من 120 تذكيرًا و12 فتحًا للإعدادات ودفعة من 24 تشغيلًا ثانويًا من المعماريتين على نفس الملف.')
say()
say('أُعيد بناء كل ملف مرتين بالبصمة نفسها. شغّلت كل حزمة مستخرجة مرتين وفُتحت الإعدادات أربع مرات. تقبّل مساعد OTS الخط الصحيح ورفض مدخل الاختبار غير الصحيح. فُحصت الملفات الـ78 في كل حزمة، ولم يسجّل Defender تهديدات. تتضمن الحزمتان 52 صورة من المجلدين بأسمائها وبايتاتها الأصلية دون ضغط ZIP. التطبيق ومساعده غير موقّعين رقميًا. النتيجة تخص هذه الملفات وهذا الفحص فقط.')
table(['النسخة','SHA-256 للحزمة','SHA-256 للبرنامج'],artifact)
say('## حدود TestSprite والمراجعة')
inventory=data('testsprite-code-summary.yaml')['source_inventory']
changes=[r['path'] for r in inventory if sha(root/r['path'])!=r['sha256']]
assert all(p.startswith('qa/') for p in changes)
prod=[r for r in inventory if not r['path'].startswith('qa/')]
prd=data('testsprite-standard-prd.json')
say(f'تم التحقق من تسجيل دخول TestSprite CLI 0.18.0. لم يظهر مشروع ويب مرتبط. أُعدّ وصف للكود وجرد {len(inventory)} ملفًا واستخدم MCP لإنتاج وثيقة متطلبات تضم {len(prd["features"])} مجموعة خصائص. تطابقت بصمات الملفات الـ{len(prod)} خارج qa في الجرد مع النسخة النهائية. تغير بعد الجرد من أدوات القياس فقط {", ".join(changes)}. يتوفر الوصف ووثيقة المتطلبات بجوار هذا الملف. لا يوفر المشغّل المتاح تحكمًا أصليًا في برنامج Win32 بهذا الشكل، ولم ينفذ TestSprite تدقيقًا سطريًا أو اختبارات على النوافذ أو يمنح شهادة نجاح. نُفّذ التحليل الساكن المحلي بواسطة Clang على وحدتي main.c وtext-layout.cpp وما تضمانه في كل معمارية دون تحذيرات مسجلة.')
say()
say('لا تشمل النتائج Windows 11 أو نظام Windows أصلي 32 بت، أو فصل الشبكة، أو قياس طاقة فعلي، أو إسبات الجهاز وإعادة تشغيل Explorer فعليًا، أو شاشات متعددة، أو كل تركيبات إعدادات النظام. لا يمكن إثبات عدم الانهيار مستقبلًا من هذه الجولات.')
say()
say('## أدلة إعادة التحقق')
say('تضم addendum-final-results السجلات الخام وبصمات ملفات التشغيل. تضم baseline عينات المقارنة فقط. مجلدات pilot تجارب وسيطة مستبعدة من النتائج. يجمع cycles.csv وdeadlines.csv الدورات والمواعيد. يحتوي desktop-checks.md تفاصيل التجربة التفاعلية. لإعادة التحقق من الأدلة شغّل python qa/report-performance.py مع مكتبة Pillow ووضع حزمتَي التشغيل في مجلد La-Taqnat-delivery المجاور لمجلد المصدر. يراجع qa/package.py سلامة الأرشيف ويفحص كل مدخل مقابل ملفه.')
out=q/'PERFORMANCE-VERIFICATION.md'
out.write_text('\n'.join(lines)+'\n',encoding='utf-8')
index=q/'evidence.json'
files=sorted(p for p in q.rglob('*') if p.is_file() and p!=index and '__pycache__' not in p.parts)
index.write_text(json.dumps({p.relative_to(q).as_posix():sha(p) for p in files},ensure_ascii=False,indent=2),encoding='utf-8')
print(len(files),'verified files indexed',len(cycles),'cycles',len(details),'scheduled displays',network,'network samples')
print(stats,idle,times,sep='\n')

