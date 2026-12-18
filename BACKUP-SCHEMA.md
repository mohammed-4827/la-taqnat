# Portable data formats

## azkar.ini

The application opens this file next to the executable. A missing file creates first-run defaults. An existing unreadable, invalid or oversized file is reported and kept. The maximum input is 524288 bytes. Close the process before hand-editing. UTF-8 with and without BOM is accepted; the writer emits BOM and CRLF.

Migration accepts v2 key/value lines and ordered zikr records. It assigns distinct positive identities in file order and retains Arabic as the UI language. On a clean install, an English Windows UI selects English; all other Windows languages select Arabic. An intentionally empty reminder list stays empty.

The current configuration starts with `latconfig=2` or `latconfig=3` for artwork. Each field below appears once. Decimal integers use ASCII digits.

| Field | Value |
|---|---|
| style, anim | 0–7 and 0–4, with legacy ordering |
| interval, duration | 5–86400 and 1–120 seconds. Duration is the fully visible dwell. |
| startup, autofit, language | 0 or 1. Language 0 is Arabic and 1 is English. |
| lastdate | Valid local calendar date YYYYMMDD for daily counts. |
| position | 0 top right, 1 top left, 2 top centre. Physical positions are independent of UI language. |
| yoffset, xmargin | 0–777 and 0–400 legacy 96-DPI units, scaled to the monitor. |
| fontindex, fontid | Indices 0–6 preserve aref-ruqaa, amiri, reem-kufi, cairo, tajawal, changa, segoe-ui. Indices 7–13 are noto-naskh-arabic, ibm-plex-sans-arabic, lalezar, markazi-text and personal-1 through personal-3. |
| cardmode, cardwidth, cardheight, overlay | Legacy, Small, Medium, Custom or Large (0–4). Custom width 96–2048 and height 48–2048 DIP. Overlay 0 uses an independent text layer on images. Overlay 1 draws directly. |
| random | Optional. 0 ordered (default), 1 shuffle eligible IDs without replacement. Cycle state is transient. |
| ink | Optional. 0 inherits the legacy foreground. Values 1–16777216 encode 1 + R + 256×G + 65536×B. |
| artwork | Optional v3 selection. A lowercase SHA-256 of a supplied JPEG, or slot-1, slot-2 or slot-3. Absence selects the retained text-only style. |
| image1 through image3 | Optional v3 embedded portable derivatives. Each stores a safe display filename, a bar, and lowercase hexadecimal for one proportionally fitted JPEG bounded by 420×140 up to 49,152 bytes. Source paths and full-size personal originals are excluded. The outer backup CRC covers these records. |
| personal1 through personal3 | Optional. Each contains the lowercase SHA-256 digest of the sanitized font, a bar, and the family name. |
| fontsize | 8–177 points. |
| entries | 0–64. |

Each reminder uses a unique `id=<positive integer>` line followed by `zikr=<limit>|<shown>|<text>`. The first two bars delimit the count fields. Subsequent bars and spaces belong to the text. Preserve the order of the pairs. Limit 0 means unlimited; otherwise 1–1000. The decoded text can contain up to 511 UTF-16 units. Within v2 text, \\ encodes a backslash, \r a carriage return and \n a line feed. Earlier payloads keep backslashes literal. NUL and invalid Unicode are rejected. A false result leaves the committed state in place.

## .latbackup v1

The maximum input is 1048576 bytes before allocation. The first line is `latbackup=1`, followed by `backupDate=YYYYMMDD`, the complete `latconfig=2` or `latconfig=3` payload, and a final `crc32=xxxxxxxx` line. The checksum is an eight-digit hexadecimal reflected CRC-32 over the exact UTF-8 bytes before the checksum line, including line breaks but excluding the optional leading UTF-8 BOM. It detects corruption and truncation; the export is plaintext. The reader also accepts latconfig=1 payloads and understands an otherwise complete older backup that omitted the language and retains the current preference.

Export snapshots committed data and live counters for the local day. No path, registry contents, temporary state, artwork or fonts are embedded. Shipped font IDs resolve in a fresh application folder. A restore validates the entire payload, shows version, date, reminder count and startup setting, resolves pending drafts and requires confirmation. A recovery copy named `azkar.ini.before-restore-<date>-<time>-<millisecond>-<process>-<sequence>.latbackup` is written beside the live file. Counts are preserved for the current date and reset when the local reference day differs.

Each durable write stages a new file in the destination directory, checks the byte count, flushes and closes it, then reads the staged bytes back before replacing the destination with a write-through move. If updating startup is part of a commit, ordinary registry and final-replacement failures are reported and rollback is attempted. A crash between updating the registry and moving the file remains a cross-resource interruption window. The Windows Run value stores the quoted executable path for the current machine.
