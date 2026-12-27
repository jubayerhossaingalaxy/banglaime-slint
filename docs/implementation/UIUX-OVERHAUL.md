# UI/UX Overhaul (branch `uiux-overhaul`, base `feature/inno-simple`)

Default English, Inno + custom native দুটোই, image background নয় — only code.

| Phase | কাজ | অবস্থা |
|---|---|---|
| 0 | Branch, baseline, আগের CI/MSVC প্রমাণ | PASS (MSVC run 52097506097) |
| 1 | Direct2D shape + DirectWrite text, 1px border pixel-snap, BindDC origin transform fix | code PASS, CI screenshot বাকি |
| 2 | Token/type/spacing/radius (`UiTokens.h`), colour token + contrast test | PASS (existing contrast test) |
| 3 | Top Bar/menu বাংলা accessibility নাম | code, PC UNVERIFIED |
| 4 | Candidate — FillRoundRect/DirectWrite পথে | code, PC UNVERIFIED |
| 5 | OSK বাংলা accessibility নাম, ENG pill border | code, CI audit বাকি |
| 6 | Settings layout helper token, crisp text/border | code, CI screenshot বাকি |
| 7 | Layout Editor বাংলা নাম | code, PC UNVERIFIED |
| 8 | Welcome/About বাংলা accessibility নাম | code, PC UNVERIFIED |
| 9 | Installer/tray — Inno simple + custom code অক্ষত, default English | আগের CI PASS |
| 10 | Tests update (delete নয়), gate, CI, screenshot, Inno exe | চলমান |

যা Windows PC-তে যাচাই হয়নি তা UNVERIFIED; CI screenshot-ই পরের প্রমাণ।
