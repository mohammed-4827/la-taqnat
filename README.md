# لا تقنط — أذكار سطح المكتب لويندوز

**لا تقنط** برنامج صغير وخفيف لويندوز يذكّرك بالأذكار أثناء عملك على الكمبيوتر. يعمل في الخلفية بهدوء، وتظهر بطاقة الذكر على الشاشة في الموعد الذي تختاره، ثم تختفي وحدها. لا يحتاج إلى تثبيت، ولا إلى إنترنت، ولا يرسل بياناتك إلى أي مكان.

الإصدار الحالي: **3.0 المحمول — 14 ديسمبر 2026**، بنسختين: 64 بت (x64) و32 بت (x86)، والكود المصدري متاح في هذا المستودع.

![بطاقة ذكر تظهر على الشاشة](screenshots/reminder-popup.png)

## لمن هذا البرنامج؟

- لمن يجلس أمام الكمبيوتر ساعات طويلة ويريد تذكيرًا لطيفًا بالأذكار دون أن يقطع عمله.
- لمن يريد برنامجًا خفيفًا جدًا لا يستهلك موارد الجهاز، خصوصًا على الأجهزة الضعيفة.
- لمن يحب تخصيص شكل التذكير: الخلفية والخط واللون والحجم والموضع والحركة.
- لمن يريد أذكارًا أو نصوص تذكير خاصة به، بحدّ يومي لكل ذكر، مع نسخة احتياطية تنتقل معه لأي جهاز.

## التحميل

الملفات المضغوطة موجودة في قسم **Releases** بجوار المشروع، وروابطها المباشرة:

| الملف | لمن؟ |
|---|---|
| [La-Taqnat-Release-x64.zip](https://github.com/mohammed-4827/la-taqnat/releases/download/v3.0/La-Taqnat-Release-x64.zip) | ويندوز 64 بت — النسخة الجاهزة للتشغيل |
| [La-Taqnat-Release-x86.zip](https://github.com/mohammed-4827/la-taqnat/releases/download/v3.0/La-Taqnat-Release-x86.zip) | ويندوز 32 بت — النسخة الجاهزة للتشغيل |
| [La-Taqnat-Release-source-and-QA.zip](https://github.com/mohammed-4827/la-taqnat/releases/download/v3.0/La-Taqnat-Release-source-and-QA.zip) | الكود المصدري كاملًا مع تقارير الاختبار |
| [SHA256SUMS.txt](https://github.com/mohammed-4827/la-taqnat/releases/download/v3.0/SHA256SUMS.txt) | بصمات SHA-256 للتأكد من سلامة الملفات |
| `La-Taqnat-3.0-Release-Report-AR.md` | تقرير اختبار الإصدار بالعربية |

## التشغيل في دقيقة

1. حمّل نسخة معمارية جهازك (x64 لويندوز 64 بت، وx86 لويندوز 32 بت).
2. فك ضغط الحزمة كاملة في مجلد تستطيع الكتابة فيه، مثل مجلد داخل المستندات.
3. افتح **LaTaqnat.exe**. تفتح الإعدادات أول مرة، وبعد إغلاقها يستمر التذكير في الخلفية.
4. ستجد أيقونة البرنامج بجوار الساعة (قد تكون ضمن الأيقونات المخفية):
   - **نقرة واحدة:** عرض الذكر التالي فورًا.
   - **نقرتان:** فتح الإعدادات.
   - **نقرة يمنى:** قائمة فيها الإيقاف المؤقت والخروج وقراءة آخر ذكر كاملًا.

لا يوجد مثبّت ولا إعدادات معقدة؛ لحذف البرنامج احذف مجلده.

## ماذا تستطيع أن تفعل به؟

### الأذكار
- أضف أي ذكر أو نص تذكير، وعدّله، ورتّب القائمة بزرّي «تحريك لأعلى» و«تحريك لأسفل».
- لكل ذكر **حدّ يومي** اختياري: إذا بلغ الذكر حدّه توقف عن الظهور بقية اليوم.
- وضعا عرض: **بالترتيب**، أو **عشوائي** دون تكرار داخل الدورة الواحدة.
- المعاينة داخل الإعدادات لا تُخصم من الحد اليومي، أما العرض اليدوي بالنقر على الأيقونة فيُحتسب منه.

### التوقيت
- اضبط الفاصل بين التذكيرات ومدة بقاء البطاقة ظاهرة على الشاشة.
- إيقاف مؤقت من قائمة الأيقونة لمدة 15 أو 30 أو 60 دقيقة، أو حتى تستأنف يدويًا.
- خيار التشغيل مع بدء ويندوز، وهو معطّل افتراضيًا.

### المظهر
- **52 خلفية مدمجة**، أو وضع «نص فقط»، أو صورك الشخصية في ثلاث خانات (PNG أو JPEG حتى 2,000,000 بايت).
- **سبعة خطوط عربية مدمجة**، وإمكانية استيراد خطك المحلي TTF أو OTF بعد فحصه داخل البرنامج.
- لون نص تختاره بنفسك، أو اختيار تلقائي للأبيض أو الأسود حسب سطوع الصورة، مع تنبيه عند ضعف التباين.
- موضع البطاقة وحجمها قابلان للضبط، بالسحب من الحواف داخل المعاينة أو بإدخال العرض والارتفاع بالأرقام.
- حركة ظهور مثل الانزلاق من الأعلى، ودمج النص مع الصورة أو رسمه في طبقة مستقلة فوقها.

![صفحة المظهر في الإعدادات](screenshots/settings-appearance.png)

![تغيير الخط وحجمه مع معاينة فورية](screenshots/settings-font.png)

## صور من داخل البرنامج

صفحة الأذكار: إضافة الذكر وتعديله وحدّه اليومي وترتيب القائمة.

![صفحة الأذكار](screenshots/settings-adhkar.jpg)

صفحة المظهر مع خلفية شتوية ومعاينة فورية للبطاقة.

![صفحة المظهر مع خلفية شتوية](screenshots/appearance-winter.jpg)

بطاقة الذكر ظاهرة أعلى الشاشة أثناء العمل.

![بطاقة ذكر بخلفية شتوية أعلى الشاشة](screenshots/reminder-winter.jpg)

![بطاقة ذكر بخلفية فسحة النيل](screenshots/reminder-nile.jpg)

قائمة الخلفيات المدمجة بأسمائها، تختار منها ما يعجبك.

![قائمة الخلفيات المدمجة](screenshots/backgrounds-list.jpg)

### اللغة والنسخ الاحتياطي
- واجهة بالعربية أو الإنجليزية، ومحرر الذكر يحتفظ باتجاه العربية في الحالتين.
- تصدير نسخة احتياطية `.latbackup` فيها الأذكار وترتيبها والحدود والعدادات والمظهر والتوقيت واللغة، واستعادتها على أي جهاز، مع حفظ نسخة من الحالة السابقة قبل الاستعادة.

## الخفة والخصوصية

- مكتوب بلغة C كبرنامج ويندوز أصلي، بلا مكتبات تشغيل إضافية.
- في قياسات الإصدار على ويندوز 10 كانت الذاكرة الخاصة نحو **1.3 ميغابايت** وهو بجوار الساعة قبل العرض، ونحو **2 ميغابايت** أثناء ظهور الإشعار. التفاصيل والأرقام كاملة في تقرير الإصدار المرفق.
- لا يحتاج إلى إنترنت، ولم ترصد فحوص الإصدار أي اتصال شبكي منه.
- إعداداتك وأذكارك تبقى في مجلد البرنامج ونسختك الاحتياطية عندك؛ احتفظ بالنسخة الاحتياطية في مكان خاص لأنها تحتوي نصوصك الفعلية.
- الحزمتان غير موقّعتين رقميًا، لذلك قد يعرض ويندوز تنبيهًا عند أول تشغيل.

## حالة الاختبار بصراحة

اختُبرت النسختان على Windows 10 x64، ونسخة x86 عبر WOW64، واجتازتا اختبارات تبديل اللغة وحفظ الأذكار واستعادتها. لم يُختبر ويندوز 32 بت الأصلي، ولا Windows 11، ولا السكون الفعلي وإعادة تشغيل Explorer وتعدد الشاشات بعد؛ هذه فحوص الإصدار العام القادمة. تجاوزت بعض دورات الإشعار في القياسات حد المعالج المستهدف 0.3% خلال دورة العرض، والأرقام منشورة كما هي في تقرير الإصدار.

## البناء من المصدر

داخل حزمة المصدر تجد الكود كاملًا. البناء يستخدم توزيعة LLVM-MinGW **20261117** مع Clang **23.1.6** وPowerShell 7:

```powershell
./build.ps1 -Architecture x64
./build.ps1 -Architecture x86
```

أهم ملفات المصدر: `main.c` لقلب البرنامج والأيقونة والتذكير والرسم، و`settings.inc` لنافذة الإعدادات، و`storage.inc` لحفظ الإعدادات والنسخ الاحتياطي، و`text-layout.cpp` لتنسيق النص العربي.

الخطوط المدمجة مرخّصة برخصة SIL Open Font License، وإشعاراتها داخل حزمة المصدر في مجلد `notices`.

## الرخصة

هذا المشروع مفتوح المصدر ومُهدى إلى الملكية العامة برخصة **Unlicense**؛ نصها الكامل في ملف [LICENSE](LICENSE). يعني أي حد يقدر يستخدم البرنامج وكوده وينسخه ويعدّله ويوزّعه ويبيعه لأي غرض، من غير أي شروط أبدًا، والبرنامج مقدّم كما هو دون أي ضمان.

---

## La-Taqnat — Desktop Adhkar for Windows (English summary)

La-Taqnat is a tiny, portable Windows program that gently reminds you of adhkar (remembrances) while you work. It runs quietly in the background and shows a reminder card on screen at the interval you choose. No installer, no internet, no data leaves your computer.

Version 3.0 (14 December 2026) ships as ready-to-run x64 and x86 ZIP packages, with the full source code and QA reports in this repository. Extract the package to a writable folder and run `LaTaqnat.exe`. Single-click the tray icon for the next reminder, double-click for Settings, right-click for pause and exit.

Features: custom reminders with optional daily limits, ordered or random display, adjustable interval and on-screen duration, 15/30/60-minute pauses, 52 built-in backgrounds plus three personal image slots, seven bundled Arabic fonts plus local font import, automatic or manual text color, resizable and repositionable card, Arabic/English interface, and `.latbackup` export/restore. In release measurements on Windows 10 it used about 1.3 MB of private memory idle in the tray. Both builds were tested on Windows 10 x64 (x86 via WOW64); native 32-bit Windows, Windows 11, physical sleep/resume, Explorer restart, and multi-monitor checks remain open, and the packages are not code-signed.
