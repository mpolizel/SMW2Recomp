/* Update check on start. See smw2_update.h. Windows only; other platforms get
 * no-op stubs and no launcher checkbox. */
#include "smw2_update.h"

#if defined(_WIN32)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <ctype.h>
#include <SDL3/SDL_messagebox.h>

#define SMW2_UPDATE_REPO "mpolizel/SMW2Recomp"
#define SMW2_UPDATE_ASSET_SUFFIX "-windows-x64.zip"

/* The updater, run by Windows PowerShell 5.1 once the game has exited. The
 * setup pack holds only the source tree and the setup program: robocopy adds
 * and replaces files and never deletes, so build\ (the rebuilt game, saves\,
 * save states, config.ini, keybinds.ini) and rom.cfg are left as they are;
 * the /XF list guards them by name as well. Touching the setup executable
 * makes it newer than the rebuilt game, which is how the setup host knows to
 * offer Generate & rebuild once instead of starting the old build; after the
 * rebuild the game is newer again and the setup hands off to it. (Forcing the
 * wizard with SNESRECOMP_FORCE_SETUP instead would be inherited by the rebuilt
 * game and bring the wizard back after every rebuild.) The setup reads the
 * ROM path from the root rom.cfg; when that is missing or stale but the
 * game's build\rom.cfg names a ROM that exists, the root one is pointed at it
 * so the player is never asked for the ROM again.
 *
 * An update must never cost the player a save. Before copying, build\saves
 * (in-game saves and save states) is copied to save-backups\<time>_before_<v>;
 * nothing ever deletes those copies. Save files are excluded from the copy by
 * name and directory, and if build\saves differs afterwards anyway, the
 * backup is put back. */
static const char kUpdaterScript[] =
  "param([string]$Root, [string]$Url, [int]$WaitPid, [string]$Version)\r\n"
  "$ErrorActionPreference = 'Stop'\r\n"
  /* Expand-Archive draws a progress bar that takes longer than the extraction. */
  "$ProgressPreference = 'SilentlyContinue'\r\n"
  "$Host.UI.RawUI.WindowTitle = \"Super Mario World 2: Yoshi's Island Recomp - updating to $Version\"\r\n"
  "try {\r\n"
  "  Write-Host \"Super Mario World 2: Yoshi's Island Recomp update to $Version\"\r\n"
  "  Wait-Process -Id $WaitPid -ErrorAction SilentlyContinue\r\n"
  "  $work = Join-Path $env:TEMP \"smw2-update-$Version\"\r\n"
  "  if (Test-Path $work) { Remove-Item -Recurse -Force $work }\r\n"
  "  New-Item -ItemType Directory $work | Out-Null\r\n"
  "  $zip = Join-Path $work 'update.zip'\r\n"
  "  Write-Host \"Downloading $Url\"\r\n"
  "  & curl.exe -L --fail -o $zip $Url\r\n"
  "  if ($LASTEXITCODE -ne 0) { throw \"download failed (curl exit $LASTEXITCODE)\" }\r\n"
  "  Write-Host 'Extracting...'\r\n"
  "  Expand-Archive -Path $zip -DestinationPath (Join-Path $work 'x')\r\n"
  "  $src = Get-ChildItem (Join-Path $work 'x') -Directory | Select-Object -First 1\r\n"
  "  if (-not $src) { throw 'the update package is empty' }\r\n"
  "  $saves = Join-Path $Root 'build\\saves'\r\n"
  "  $backup = $null\r\n"
  "  $hashes = { @(Get-ChildItem -LiteralPath $saves -Recurse -File | Sort-Object FullName | "
      "ForEach-Object { $_.FullName + '|' + (Get-FileHash -LiteralPath $_.FullName).Hash }) -join \"`n\" }\r\n"
  "  if (Test-Path -LiteralPath $saves) {\r\n"
  "    $backup = Join-Path $Root ('save-backups\\' + (Get-Date -Format 'yyyy-MM-dd_HHmmss') + \"_before_$Version\")\r\n"
  "    Write-Host \"Backing up your saves and save states to $backup\"\r\n"
  "    & robocopy.exe $saves $backup /E /R:2 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null\r\n"
  "    if ($LASTEXITCODE -ge 8) { throw \"the save backup failed (robocopy exit $LASTEXITCODE)\" }\r\n"
  "    $before = & $hashes\r\n"
  "  }\r\n"
  /* The menu's own file is replaced too: close it if it is still open, and
   * move the file aside, which Windows allows even while it runs. */
  "  $menuDir = Join-Path $Root 'snesmenu'\r\n"
  "  $menu = Join-Path $menuDir 'SMW2Menu.exe'\r\n"
  "  Get-Process SMW2Menu -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $menu } | "
      "ForEach-Object { [void]$_.CloseMainWindow(); [void]$_.WaitForExit(5000) }\r\n"
  "  if (Test-Path -LiteralPath $menu) {\r\n"
  "    Get-ChildItem -LiteralPath $menuDir -Filter *.old | Remove-Item -Force -ErrorAction SilentlyContinue\r\n"
  "    Rename-Item -LiteralPath $menu ('SMW2Menu.' + (Get-Date -Format 'HHmmss') + '.old') -ErrorAction SilentlyContinue\r\n"
  "  }\r\n"
  "  Write-Host 'Installing (saves, save states and settings are kept)...'\r\n"
  "  & robocopy.exe $src.FullName $Root /E /R:2 /W:1 /NFL /NDL /NJH /NJS /NP "
      "/XF config.ini keybinds.ini rom.cfg update.ini *.srm *.sav *.thumb *.bak *.state "
      "/XD saves save-backups | Out-Null\r\n"
  "  if ($LASTEXITCODE -ge 8) { throw \"copy failed (robocopy exit $LASTEXITCODE)\" }\r\n"
  "  if ($backup -and (& $hashes) -ne $before) {\r\n"
  "    & robocopy.exe $backup $saves /E /IS /IT /R:2 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null\r\n"
  "    Write-Host 'Your saves were changed during the copy and have been restored from the backup.' -ForegroundColor Yellow\r\n"
  "  }\r\n"
  "  $romCfg = Join-Path $Root 'rom.cfg'\r\n"
  "  $gameRomCfg = Join-Path $Root 'build\\rom.cfg'\r\n"
  "  $rootRom = if (Test-Path -LiteralPath $romCfg) { (Get-Content -LiteralPath $romCfg -Raw).Trim() } else { '' }\r\n"
  "  if ((-not $rootRom -or -not (Test-Path -LiteralPath $rootRom)) -and (Test-Path -LiteralPath $gameRomCfg)) {\r\n"
  "    $gameRom = (Get-Content -LiteralPath $gameRomCfg -Raw).Trim()\r\n"
  "    if ($gameRom -and (Test-Path -LiteralPath $gameRom)) {\r\n"
  "      [IO.File]::WriteAllText($romCfg, $gameRom)\r\n"
  "      Write-Host \"Keeping your ROM: $gameRom\"\r\n"
  "    }\r\n"
  "  }\r\n"
  "  $setup = Join-Path $Root 'SuperMarioWorld2YoshisIslandSNESRecomp.exe'\r\n"
  "  (Get-Item -LiteralPath $setup).LastWriteTime = Get-Date\r\n"
  "  Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue\r\n"
  "  Write-Host ''\r\n"
  "  Write-Host 'Done. The setup window opens next: press BUILD THE GAME (or Generate & rebuild) to finish.'\r\n"
  "  $psi = New-Object System.Diagnostics.ProcessStartInfo $setup\r\n"
  "  $psi.WorkingDirectory = $Root\r\n"
  "  [void][System.Diagnostics.Process]::Start($psi)\r\n"
  "  Start-Sleep -Seconds 4\r\n"
  "} catch {\r\n"
  "  Write-Host ''\r\n"
  "  Write-Host \"Update failed: $_\" -ForegroundColor Red\r\n"
  "  Write-Host 'Your game, saves and settings were not changed by the failed step.'\r\n"
  "  if ($backup) { Write-Host \"A copy of your saves is in $backup\" }\r\n"
  "  Read-Host 'Press Enter to close'\r\n"
  "}\r\n";

static int ExeDir(wchar_t *out, size_t cap) {
  DWORD n = GetModuleFileNameW(NULL, out, (DWORD)cap);
  if (n == 0 || n >= cap) return 0;
  wchar_t *slash = wcsrchr(out, L'\\');
  if (!slash) return 0;
  *slash = 0;
  return 1;
}

/* update.ini sits beside the game. The setup program asks on the game's behalf
 * before it opens the menu, so it reads the choice kept in build\, where the
 * game and the menu save it: an OFF must hold whichever program is started. */
static int SettingsPath(wchar_t *out, size_t cap) {
  wchar_t sub[MAX_PATH];
  if (!ExeDir(out, cap)) return 0;
  if (swprintf(sub, MAX_PATH, L"%ls\\build\\SuperMarioWorld2YoshisIslandSNESRecomp.exe", out) > 0 &&
      GetFileAttributesW(sub) != INVALID_FILE_ATTRIBUTES &&
      wcscat_s(out, cap, L"\\build") != 0)
    return 0;
  return wcscat_s(out, cap, L"\\update.ini") == 0;
}

int Smw2UpdateGetEnabled(void) {
  wchar_t path[MAX_PATH];
  if (!SettingsPath(path, MAX_PATH)) return 1;
  return GetPrivateProfileIntW(L"Update", L"CheckOnStart", 1, path) != 0;
}

void Smw2UpdateSetEnabled(int enabled) {
  wchar_t path[MAX_PATH];
  if (!SettingsPath(path, MAX_PATH)) return;
  WritePrivateProfileStringW(L"Update", L"CheckOnStart", enabled ? L"1" : L"0", path);
}

static int PathExists(const wchar_t *dir, const wchar_t *name) {
  wchar_t p[MAX_PATH];
  if (swprintf(p, MAX_PATH, L"%ls\\%ls", dir, name) < 0) return 0;
  return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
}

/* The install root: the setup pack's top folder, which is the executable's
 * own folder for the setup program and its parent for the game in build\. */
static int FindInstallRoot(wchar_t *root, size_t cap) {
  if (!ExeDir(root, cap)) return 0;
  for (int up = 0; up < 3; up++) {
    if (PathExists(root, L"rom_identity.txt") && PathExists(root, L"snesrecomp"))
      return 1;
    wchar_t *slash = wcsrchr(root, L'\\');
    if (!slash) return 0;
    *slash = 0;
  }
  return 0;
}

/* Runs a command line with no window and waits up to timeout_ms. */
static int RunHidden(wchar_t *cmdline, DWORD timeout_ms) {
  STARTUPINFOW si = {sizeof si};
  PROCESS_INFORMATION pi;
  DWORD code = 1;
  if (!CreateProcessW(NULL, cmdline, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL,
                      NULL, &si, &pi))
    return 0;
  if (WaitForSingleObject(pi.hProcess, timeout_ms) == WAIT_TIMEOUT)
    TerminateProcess(pi.hProcess, 1);
  GetExitCodeProcess(pi.hProcess, &code);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return code == 0;
}

/* The string value of the first "key": "..." after from, or 0. */
static int JsonString(const char *from, const char *key, char *out, size_t cap,
                      const char **after) {
  char pattern[64];
  snprintf(pattern, sizeof pattern, "\"%s\"", key);
  const char *p = strstr(from, pattern);
  if (!p) return 0;
  p = strchr(p + strlen(pattern), '"');
  if (!p) return 0;
  p++;
  size_t n = 0;
  while (*p && *p != '"' && n + 1 < cap) out[n++] = *p++;
  out[n] = 0;
  if (after) *after = p;
  return n > 0;
}

/* The string value of "key" with its JSON escapes decoded (\n, \", \\,
 * \uXXXX as UTF-8). An empty or null value gives 0. */
static void PutUtf8(char *out, size_t *n, size_t cap, unsigned v) {
  if (v < 0x80) { if (*n + 1 < cap) out[(*n)++] = (char)v; }
  else if (v < 0x800) {
    if (*n + 2 < cap) { out[(*n)++] = (char)(0xC0 | (v >> 6)); out[(*n)++] = (char)(0x80 | (v & 0x3F)); }
  } else if (v < 0x10000) {
    if (*n + 3 < cap) {
      out[(*n)++] = (char)(0xE0 | (v >> 12)); out[(*n)++] = (char)(0x80 | ((v >> 6) & 0x3F));
      out[(*n)++] = (char)(0x80 | (v & 0x3F));
    }
  } else if (*n + 4 < cap) {
    out[(*n)++] = (char)(0xF0 | (v >> 18)); out[(*n)++] = (char)(0x80 | ((v >> 12) & 0x3F));
    out[(*n)++] = (char)(0x80 | ((v >> 6) & 0x3F)); out[(*n)++] = (char)(0x80 | (v & 0x3F));
  }
}

static int Hex4(const char *p, unsigned *v) {
  *v = 0;
  for (int i = 0; i < 4; i++) {
    int c = (unsigned char)p[i];
    if (!isxdigit(c)) return 0;
    *v = *v * 16 + (unsigned)(isdigit(c) ? c - '0' : tolower(c) - 'a' + 10);
  }
  return 1;
}

static int JsonStringFull(const char *from, const char *key, char *out, size_t cap) {
  char pattern[64];
  snprintf(pattern, sizeof pattern, "\"%s\"", key);
  const char *p = strstr(from, pattern);
  if (!p) return 0;
  p += strlen(pattern);
  while (*p == ' ' || *p == ':' || *p == '\t') p++;
  if (*p != '"') return 0;  /* null */
  p++;
  size_t n = 0;
  while (*p && *p != '"') {
    char c = *p++;
    if (c != '\\') { if (n + 1 < cap) out[n++] = c; continue; }
    c = *p;
    if (!c) break;
    p++;
    unsigned v;
    switch (c) {
      case 'n': if (n + 1 < cap) out[n++] = '\n'; break;
      case 'r': break;
      case 't': if (n + 1 < cap) out[n++] = ' '; break;
      case 'u':
        if (!Hex4(p, &v)) break;
        p += 4;
        if (v >= 0xD800 && v < 0xDC00 && p[0] == '\\' && p[1] == 'u') {
          unsigned lo;
          if (Hex4(p + 2, &lo) && lo >= 0xDC00 && lo < 0xE000) {
            v = 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00);
            p += 6;
          }
        }
        if (v >= 0xD800 && v < 0xE000) v = '?';
        PutUtf8(out, &n, cap, v);
        break;
      default: if (n + 1 < cap) out[n++] = c; break;  /* \" \\ \/ */
    }
  }
  out[n] = 0;
  return n > 0;
}

/* Release notes (Markdown) as short plain text for the prompt: the generic
 * setup-pack paragraph, the donation line and the checksum are left out;
 * headings, bold, code marks and links become plain words. */
static void NotesToPlain(const char *md, char *out, size_t cap) {
  size_t n = 0;
  int blank = 1;
  const size_t limit = cap > 1700 ? 1500 : cap - 200;
  out[0] = 0;
  while (*md) {
    const char *eol = strchr(md, '\n');
    size_t len = eol ? (size_t)(eol - md) : strlen(md);
    char line[2048];
    if (len >= sizeof line) len = sizeof line - 1;
    memcpy(line, md, len);
    line[len] = 0;
    md += len + (eol ? 1 : 0);
    if (strstr(line, "setup pack") || strstr(line, "Buy me a coffee") ||
        strncmp(line, "SHA-256", 7) == 0)
      continue;
    char clean[2048];
    size_t k = 0;
    const char *s = line;
    while (*s == '#') s++;
    while (*s == ' ') s++;
    if (s[0] == '-' && s[1] == ' ') {
      clean[k++] = (char)0xE2; clean[k++] = (char)0x80; clean[k++] = (char)0xA2;  /* bullet */
      clean[k++] = ' ';
      s += 2;
    }
    while (*s && k + 4 < sizeof clean) {
      if (s[0] == '*' && s[1] == '*') { s += 2; continue; }
      if (*s == '`') { s++; continue; }
      if (*s == '[') {  /* [text](url) -> text */
        const char *close = strchr(s, ']');
        if (close && close[1] == '(' && strchr(close, ')')) {
          for (const char *t = s + 1; t < close && k + 4 < sizeof clean; t++) clean[k++] = *t;
          s = strchr(close, ')') + 1;
          continue;
        }
      }
      clean[k++] = *s++;
    }
    clean[k] = 0;
    if (!k) {
      if (!blank && n + 1 < cap) { out[n++] = '\n'; blank = 1; }
      continue;
    }
    if (n + k + 2 > limit) {
      const char *more = "...\n(The full notes are on the release page.)\n";
      if (n + strlen(more) + 1 < cap) { memcpy(out + n, more, strlen(more)); n += strlen(more); }
      break;
    }
    memcpy(out + n, clean, k);
    n += k;
    out[n++] = '\n';
    blank = 0;
  }
  while (n && out[n - 1] == '\n') n--;
  out[n] = 0;
}

/* Hard-wraps every line of in at about `width` characters (UTF-8 aware),
 * so the message box stays narrow: Windows sizes it to its longest line.
 * A bullet's continuation lines are indented under its text. */
static void WrapText(const char *in, char *out, size_t cap, int width) {
  size_t n = 0;
  while (*in) {
    const char *eol = strchr(in, '\n');
    const char *end = eol ? eol : in + strlen(in);
    const int bullet = (unsigned char)in[0] == 0xE2 && (unsigned char)in[1] == 0x80 &&
                       (unsigned char)in[2] == 0xA2;
    const char *p = in;
    int first = 1;
    while (p < end) {
      const int indent = (!first && bullet) ? 2 : 0;
      int cols = indent;
      const char *q = p, *cut = NULL;
      while (q < end && cols < width) {  /* last space before `width` columns */
        if (*q == ' ') cut = q;
        q++;
        while (q < end && ((unsigned char)*q & 0xC0) == 0x80) q++;
        cols++;
      }
      if (q >= end) cut = end;
      else if (!cut || cut == p) cut = q;  /* one very long word: break it */
      if (n + indent + (size_t)(cut - p) + 2 >= cap) goto done;
      for (int i = 0; i < indent; i++) out[n++] = ' ';
      memcpy(out + n, p, (size_t)(cut - p));
      n += (size_t)(cut - p);
      p = cut;
      while (p < end && *p == ' ') p++;
      if (p < end) out[n++] = '\n';
      first = 0;
    }
    if (!eol || n + 2 >= cap) break;
    out[n++] = '\n';
    in = eol + 1;
  }
done:
  out[n] = 0;
}

static char s_release_body[65536];

/* "v1.2.3" / "1.2.3" -> comparable integer; 0 when it does not parse. */
static long VersionValue(const char *s) {
  int a = 0, b = 0, c = 0;
  if (*s == 'v' || *s == 'V') s++;
  if (sscanf(s, "%d.%d.%d", &a, &b, &c) < 2) return 0;
  return (long)a * 1000000L + (long)b * 1000L + c;
}

/* Latest release tag and its Windows setup-pack URL from the GitHub API. */
static int FetchLatest(char *tag, size_t tag_cap, char *url, size_t url_cap) {
  wchar_t tmp_dir[MAX_PATH], json_path[MAX_PATH], cmd[2048];
  if (!GetTempPathW(MAX_PATH, tmp_dir)) return 0;
  swprintf(json_path, MAX_PATH, L"%lssmw2-latest-release.json", tmp_dir);
  DeleteFileW(json_path);
  swprintf(cmd, 2048,
           L"curl.exe -s -L --fail --connect-timeout 3 --max-time 6 "
           L"-H \"Accept: application/vnd.github+json\" "
           L"-H \"User-Agent: SuperMarioWorld2YoshisIslandSNESRecomp-updater\" -o \"%ls\" "
           L"https://api.github.com/repos/" L"" SMW2_UPDATE_REPO L"/releases/latest",
           json_path);
  if (!RunHidden(cmd, 8000)) return 0;

  FILE *f = _wfopen(json_path, L"rb");
  if (!f) return 0;
  static char json[262144];
  size_t n = fread(json, 1, sizeof json - 1, f);
  fclose(f);
  DeleteFileW(json_path);
  json[n] = 0;

  if (!JsonString(json, "tag_name", tag, tag_cap, NULL)) return 0;
  if (!JsonStringFull(json, "body", s_release_body, sizeof s_release_body))
    s_release_body[0] = 0;
  const char *p = json;
  char candidate[1024];
  while (JsonString(p, "browser_download_url", candidate, sizeof candidate, &p)) {
    size_t len = strlen(candidate), sl = strlen(SMW2_UPDATE_ASSET_SUFFIX);
    if (len > sl && strcmp(candidate + len - sl, SMW2_UPDATE_ASSET_SUFFIX) == 0 &&
        strlen(candidate) < url_cap) {
      strcpy(url, candidate);
      return 1;
    }
  }
  return 0;
}

static int StartUpdater(const wchar_t *root, const char *url, const char *tag) {
  wchar_t tmp_dir[MAX_PATH], script[MAX_PATH], cmd[4096], wurl[1024], wtag[64];
  if (!GetTempPathW(MAX_PATH, tmp_dir)) return 0;
  swprintf(script, MAX_PATH, L"%lssmw2-update.ps1", tmp_dir);
  FILE *f = _wfopen(script, L"wb");
  if (!f) return 0;
  fputs(kUpdaterScript, f);
  fclose(f);
  MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 1024);
  MultiByteToWideChar(CP_UTF8, 0, tag, -1, wtag, 64);
  swprintf(cmd, 4096,
           L"powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"%ls\" "
           L"-Root \"%ls\" -Url \"%ls\" -WaitPid %lu -Version \"%ls\"",
           script, root, wurl, (unsigned long)GetCurrentProcessId(), wtag);
  STARTUPINFOW si = {sizeof si};
  PROCESS_INFORMATION pi;
  if (!CreateProcessW(NULL, cmd, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL,
                      root, &si, &pi))
    return 0;
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return 1;
}

void Smw2UpdateCheckOnStart(const char *current_version) {
  wchar_t root[MAX_PATH];
  char tag[64], url[1024];
  /* A test install can pretend to be older to see the prompt. */
  const char *pretend = getenv("SMW2_UPDATE_PRETEND_VERSION");
  if (pretend && VersionValue(pretend)) current_version = pretend;
  if (!current_version || !VersionValue(current_version)) return;  /* "dev" */
  if (!Smw2UpdateGetEnabled()) return;
  /* Started by RecompLauncher: it installs and updates this game itself, from
   * the same GitHub releases, checking each download and backing the saves up
   * first. A prompt of ours on top would replace the folder behind its back,
   * so the check steps aside there and stays for every other start. */
  {
    const char *rl = getenv("RECOMPLAUNCHER");
    if (rl && strcmp(rl, "1") == 0) {
      fprintf(stderr, "[update] started by RecompLauncher, which keeps the game up to date\n");
      return;
    }
  }
  {
    const char *done = getenv("SNESRECOMP_UPDATE_CHECKED");
    if (done && strcmp(done, "1") == 0) return;
  }
  if (!FindInstallRoot(root, MAX_PATH)) return;
  if (PathExists(root, L".git")) return;  /* a checkout updates through git */
  if (!FetchLatest(tag, sizeof tag, url, sizeof url)) {
    fprintf(stderr, "[update] no release information (offline?)\n");
    return;
  }
  fprintf(stderr, "[update] installed %s, latest %s\n", current_version, tag);
  if (VersionValue(tag) <= VersionValue(current_version)) return;

  {
    wchar_t path[MAX_PATH], skipped[64] = L"";
    wchar_t wtag_skip[64];
    MultiByteToWideChar(CP_UTF8, 0, tag, -1, wtag_skip, 64);
    if (SettingsPath(path, MAX_PATH))
      GetPrivateProfileStringW(L"Update", L"SkipVersion", L"", skipped, 64, path);
    if (skipped[0] && wcscmp(skipped, wtag_skip) == 0) {
      fprintf(stderr, "[update] %s was skipped by the player\n", tag);
      return;
    }
  }

  /* What changed, then Update now / Skip this version / Later. */
  static char notes[4096], raw[6144], text[8192];
  NotesToPlain(s_release_body, notes, sizeof notes);
  snprintf(raw, sizeof raw,
           "Super Mario World 2: Yoshi's Island Recomp %s is available (you have %s).\n\n"
           "%s%s"
           "Update now: the game closes, the update is downloaded and installed, "
           "and the setup window opens to rebuild the game. Your in-game saves, "
           "save states and settings are kept, and a copy of your saves is made "
           "first in the save-backups folder.\n\n"
           "Skip this version: you are not asked about %s again; a newer "
           "version will still be offered.\n\n"
           "You can turn this check off in the menu: OPTIONS, UPDATES, "
           "CHECK ON START.",
           tag, current_version, notes[0] ? "What's new:\n" : "",
           notes[0] ? strcat(notes, "\n\n") : "", tag);
  WrapText(raw, text, sizeof text, 90);
  const SDL_MessageBoxButtonData buttons[] = {
    {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Update now"},
    {0, 2, "Skip this version"},
    {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Later"},
  };
  const SDL_MessageBoxData box = {
    SDL_MESSAGEBOX_INFORMATION | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT, NULL,
    "Super Mario World 2: Yoshi's Island Recomp - update available", text, 3, buttons, NULL};
  int choice = 0;
  if (!SDL_ShowMessageBox(&box, &choice)) {
    static wchar_t wtext[8192];
    MultiByteToWideChar(CP_UTF8, 0, text, -1, wtext, 8192);
    choice = MessageBoxW(NULL, wtext, L"Super Mario World 2: Yoshi's Island Recomp - update available",
                         MB_YESNO | MB_ICONINFORMATION | MB_TOPMOST) == IDYES ? 1 : 0;
  }
  if (choice == 2) {
    wchar_t path[MAX_PATH], wtag_skip[64];
    MultiByteToWideChar(CP_UTF8, 0, tag, -1, wtag_skip, 64);
    if (SettingsPath(path, MAX_PATH))
      WritePrivateProfileStringW(L"Update", L"SkipVersion", wtag_skip, path);
    fprintf(stderr, "[update] the player skipped %s\n", tag);
    return;
  }
  if (choice != 1)
    return;
  if (!StartUpdater(root, url, tag)) {
    MessageBoxW(NULL, L"The updater could not be started. The game will run as is.",
                L"Super Mario World 2: Yoshi's Island Recomp", MB_OK | MB_ICONWARNING | MB_TOPMOST);
    return;
  }
  fprintf(stderr, "[update] updater started for %s; exiting\n", tag);
  {
    const char *menu = getenv("SNESRECOMP_MENU");
    exit(menu && strcmp(menu, "1") == 0 ? SMW2_EXIT_UPDATING : 0);
  }
}

#else

void Smw2UpdateCheckOnStart(const char *current_version) { (void)current_version; }
int Smw2UpdateGetEnabled(void) { return 0; }
void Smw2UpdateSetEnabled(int enabled) { (void)enabled; }

#endif
