## تحديث ملاءمة الصور

- تعيد البطاقة التلقائية توزيع سطور الذكر وفق عرض الصورة المربعة أو الطولية. يبقى المقاس اليدوي كما حدده المستخدم.

## تحديث الواجهة بعد اختبار ويندوز على 32 و64 بت

- تطابق عينة اللون النص المعروض فور تغيير الخلفية. يختار التطبيق الأبيض أو الأسود تلقائيًا عند عدم وجود اختيار يدوي ويشير إلى ذلك في الإعدادات.
- يحافظ التطبيق على لون المستخدم ويعرض تنبيهًا عند ضعف التباين مع الصورة. عند تعذّر قراءة الخلفية يختار أرضية للنص تحافظ على وضوحه.

## إصدار الاستقرار بتاريخ 14 ديسمبر 2026

- تُنسخ الأذكار والصور المستخدمة فقط، وتُمسح البايتات التي حُذفت أو اختُصرت. تتحرر مساحة المحرر عند إغلاق نافذة الإعدادات.
- يقرأ العامل الخلفي بيانات الصورة الفعلية ويحررها عند الفشل والإغلاق. ينتظر التطبيق اكتمال العمل قبل الخروج.
- أزيلت إعادة رسم مكررة من نهاية الحركة. أضفت معالجة لفشل مؤقت الحركة أو الإخفاء وتحرير تخطيط النص بعد اكتمال الرسم.
- بقيت النسخة المحمولة وملفات azkar.ini والنسخ الاحتياطية متوافقة مع الإصدار السابق.

## تحديث الذاكرة بتاريخ 14 ديسمبر 2026

- قلّ حجم مكدس التشغيل والحفظ والاستعادة. تُحرّر مساحة العمل المؤقتة بعد انتهاء القراءة أو الاستعادة أو تحديث العدّادات.
- تُفحص الملفات المؤقتة على دفعات حجمها 8 كيبيبايت قبل الاستبدال، مع حفظ النسخة السابقة عند الفشل.
- تُحرّر موارد المعاينة عند مغادرة صفحة المظهر. تُقارن الصور حسب بايتاتها المستخدمة فقط.
- بقي تنسيق النسخ الاحتياطية وموعد الإشعارات وسلوك الفتح الأول كما في إصدار الجولات السابقة.

## مرشح الجولات 0–6

- أصبح فحص الخط في مهمة مستقلة قابلة للإلغاء، مع إنهاء أداة الفحص عند خروج التطبيق.
- يبدأ اختيار الخط من مجلد البرنامج. لا يُعتمد خط إلا بعد اكتمال التحقق.
- يقتصر نقل بكسلات النص على حدود الحروف المرسومة. يتم ترميز الصور على دفعات دون تغيير صيغة الحفظ.
- حزم التجربة منفصلة عن النسخة السابقة. راجع تقرير الاختبارات المرفق مع المصدر قبل الاعتماد.

## الجولة الأولى

حفظ متكرر دون إخفاء النافذة، وإشعار بعد الحفظ. تحسين ترحيل ملف البداية وحماية تسجيل التشغيل التلقائي وتفادي تكرار الذكر عند تغيّر اليوم إن توفر بديل.

# 2026-12-13 · نسخة اختبار محلية

- فتح الإعدادات مرة واحدة عند تشغيل الحزمة الجديدة. يستمر التشغيل التالي بجوار الساعة.
- تحرير نافذة الإعدادات عند الإغلاق، وإلغاء الاحتفاظ بتنسيق الخط والخلفية المحجّمة بين التنبيهات. يبدأ تجهيز الصورة قبل الموعد بنصف ثانية.
- إصلاح موضع اللغة وعرض الأزرار عند التمرير وإعادة الفتح.
- إضافة ترتيب الأذكار والعرض العشوائي ولون النص مع حفظها في البيانات والنسخ الاحتياطية.
- فصل طبقة النص الاختيارية فوق الصورة، وإزالة المستطيل الأبيض، واستيراد الصور بنافذة النظام مع الحفاظ على النسبة.
- تحديد انتظار أول تنبيه عند بدء التشغيل بحد أقصى 55 ثانية قبل زمن الرسم والحركة.
- قد ترفض الإصدارات القديمة الحقول الجديدة. احتفظ بنسخة من بياناتك قبل النقل.

# 3.0 candidate — لا تقنط

- Continued the v2 native C and Win32 implementation. Added the approved paper-doorway brand and a bilingual native Settings window.
- Separated live reminder state from editable settings. Added stable reminder identity, explicit draft actions and an independent inline preview.
- Added versioned portable backups, strict UTF-8 input checks, atomic file replacement, startup reconciliation and pre-restore recovery.
- Retained the shipped v2 example and clean first-run defaults, scheduling, quotas, tray operations, all themes and motion modes.
- Changed the controller to a hidden top-level window for shell/power broadcasts. Separated tray single-click and double-click handling.
- Use the monitor under the pointer, its work area and DPI for popup placement. Load each selected private font on demand.
- Added bilingual usage instructions, pinned build inputs, regenerated resources and real Windows QA. See the verification report for release status.
## Offline candidate, 8 December 2026

- Added separate x86 and x64 builds, a local custom-font picker and private font validation with OpenType Sanitizer. The seven built-in families are available offline.
- Added card-size presets and custom dimensions, two text placements, DirectWrite text layout and a complete reading view from the tray menu.
- Corrected language selection by keyboard. Highlighting an option in an open list preserves the current layout until the user accepts it. Escape restores the original choice. The editor keeps its Arabic paragraph direction in either interface.
- Saving a language or lowering a daily limit preserves the actual number of reminders already shown that day.
- The latest independent build fingerprints are in qa/clean-builds-offline.json. The native dialog and storage logs identify each architecture.

## 9 December 2026

- Reused the DirectWrite text layout when adjusting the reminder width and skipped redundant GDI measurement when DirectWrite succeeds. The slide animation sets its opacity once at the start.
- Updated native checks for language switching, page navigation and the editing session. Added real-timer observations, full reminder-cycle measurements and independent private-resident memory measurements on x86 and x64.

## Artwork addendum

- Added 52 supplied JPEG backgrounds with original filenames and content-based IDs, three personal image slots, proportional fit, direct preview resizing and an opaque below-image text panel.
- Added the one-shot waitable deadline timer and 15-, 30- and 60-minute in-memory pauses. An optional local diagnostics file records due, wake, readable and end timestamps. Normal runs do not open this file.
- Retained legacy portable data. The new image records are written by the same atomic config and backup transactions.
