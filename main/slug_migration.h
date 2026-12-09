#pragma once
// WHY2025: the WHY2025 apps moved from nl.why2025.<app> to com.github.sebastius.<app> (the naming rule of the
// Tanmatsu app repository). Installed apps keep working: their AppFS entry, app folder and favourite are renamed.

void slug_migration_internal(void);              // AppFS, /int/apps and favourites: after appfsInit
void slug_migration_folders(const char* base);  // "<mount>/apps": after mounting a storage device
