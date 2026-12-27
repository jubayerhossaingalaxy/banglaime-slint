# UI/UX আধুনিকায়ন — B01–B40 অবস্থা (২০২৬-১২-২৭)

ভিত্তি branch `feature/inno-simple`। Default English: install-এর পর Top Bar English, অভ্র বাছলেই বাংলা।
যা Windows PC-তে যাচাই হয়নি তা UNVERIFIED।

| ID | অবস্থা | মূল কারণ / বদল |
|---|---|---|
| B01 | ঠিক (আগের) | সব installed file rename-aside, locked .sbd-তে Access denied নয় |
| B02 | ঠিক | নতুন সংস্করণ না থাকলে হালনাগাদ বোতাম নিষ্ক্রিয় |
| B03 | আংশিক | একই settings state; OSK/TopBar broadcast আছে, PC UNVERIFIED |
| B04 | আগে থেকেই | ThemedMenu এক popup, Esc/বাইরে click বন্ধ |
| B05 | আংশিক | label measure করে ছোট font; বড় লেখায় scroll বাকি |
| B06 | আগে থেকেই | menu প্রস্থ text মেপে |
| B07 | ঠিক | সতর্কতা wrap, বোতামের ওপরে নয় |
| B08 | আংশিক | card আছে; পুরো ৪-card পুনর্গঠন বাকি |
| B09 | ঠিক | শেষ লেআউট মনে রাখলে শুরুর বাছাই নিষ্ক্রিয় |
| B10 | ঠিক | "টিক দিলে" → "চালু করলে" |
| B11 | বাকি | চেহারা এক কলাম পুনর্গঠন হয়নি |
| B12 | আগে থেকেই | toggle token রং, নীল নয় |
| B13 | ঠিক | focus ring শুধু keyboard-এ |
| B14 | আগে থেকেই | tooltip delay 600ms |
| B15 | ঠিক | "Input tab" → "লেখা tab" |
| B16 | আংশিক | সাহায্য লেখা আছে; পুনর্গঠন বাকি |
| B17 | ঠিক | "F10 (Default)" → "F10", আসল আচরণ F10 |
| B18 | বাকি | About আলাদা window-ই আছে |
| B19 | আংশিক | এক About পথ; Settings পরিচিতি পেজ বাকি |
| B20 | ঠিক | সৎ বোতাম "সেটিংসে হালনাগাদ", attribution মোছে না |
| B21 | আংশিক | এক logo; credit পাঠযোগ্যতা PC UNVERIFIED |
| B22 | ঠিক | license viewer বাংলা শিরোনাম, theme token |
| B23 | ঠিক | menu/tray/editor বাংলা label |
| B24 | ঠিক | English নিরপেক্ষ রং, লাল error নয় |
| B25 | ঠিক | idle opacity ন্যূনতম ৭০% |
| B26 | আংশিক | drag/অবস্থান মনে রাখে; প্রথম অবস্থান PC UNVERIFIED |
| B27 | ঠিক | লুকাও icon সরাসরি tray |
| B28 | আগে থেকেই | tick/arrow আলাদা অর্থে |
| B29 | ঠিক | header "সুবর্ণ", একই layout তালিকা |
| B30 | ঠিক | বাংলা mode-এ বাংলা বড় মাঝখানে |
| B31 | ঠিক | একই চিহ্ন দুবার নয় |
| B32 | ঠিক | ENG pill নিরপেক্ষ, segmented |
| B33 | আংশিক | OSK size setting এখন পড়ে; ন্যূনতম ৪০% |
| B34 | আংশিক | Caps আসল অবস্থা sync; PC UNVERIFIED |
| B35 | ঠিক | শিরোনাম "লেআউট পরীক্ষা ও স্বয়ংশুদ্ধি" |
| B36 | ঠিক | editor সহজ বাংলা |
| B37 | আংশিক | validation যোগ; rule তালিকা/delete বাকি |
| B38 | ঠিক | নাম বদল হয়েছে |
| B39 | ঠিক | installer এক ভাষা বাংলা, license page বাদ |
| B40 | বাকি | code signing certificate নেই, Unknown publisher থাকবে |

নতুন পাওয়া: N01 Exit-এ English ফেরা (ঠিক), N02 tray License ভুল window (ঠিক),
N03 tray tooltip English-এ layout নাম (ঠিক), N04 OSK size setting কাজ করত না (ঠিক),
N05 rule validation ছিল না (ঠিক), N06 struct default engine-এর জন্য true থাকে; Default English install/host স্তরে।
