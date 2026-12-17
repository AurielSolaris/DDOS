# 20. File Manager and Notepad

Open File Manager on D: and right-click empty space. Create a new folder with an unused name, open it and create `note.txt`. Enter confirms a name and F4 cancels. Double-click the file to open Notepad, type two lines and save with Ctrl+S. Reopen it to verify the contents.

## Copy and edit safely

Copy the file into a different writable directory. Paste again to check collision handling. File Manager refuses to overwrite an existing destination. Delete works on files and empty directories. B: is a useful source for copies. Save edits on D: or writable USB storage.

Notepad handles ASCII files up to 32 KiB. It reads LF and CRLF and writes LF. Saving can therefore change the byte length even when the lines look identical.

## Recover a failed save

Notepad creates a temporary sibling exclusively, writes the buffer and checks close. For replacement it moves the old file to a backup before renaming the temporary file into place. If installation fails it attempts to restore the original. Record any backup path shown in the message before retrying. These separate renames leave a recovery window if power fails.

## Source files

[`ddos/desktop/file_manager.c`](../../ddos/desktop/file_manager.c) · [`ddos/desktop/notepad.c`](../../ddos/desktop/notepad.c)

---

[← Display settings and typography](19-settings.md) · [DDOS chapters](README.md) · [Calculator, Calendar, Clock and Snake →](21-apps.md)
