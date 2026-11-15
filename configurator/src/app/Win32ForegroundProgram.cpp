#include "Win32ForegroundProgram.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>

Win32ForegroundProgram::Win32ForegroundProgram(QObject* parent)
    : ForegroundProgram(parent) {
  connect(&timer_, &QTimer::timeout, this, &Win32ForegroundProgram::poll);
  timer_.start(kPollMs);
  poll();
}

QString Win32ForegroundProgram::executableOf(unsigned long processId) {
  // A snapshot of the process list: names every process without opening
  // any of them.
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return {};
  QString name;
  PROCESSENTRY32W entry{};
  entry.dwSize = sizeof(entry);
  for (BOOL more = Process32FirstW(snapshot, &entry); more;
       more = Process32NextW(snapshot, &entry)) {
    if (entry.th32ProcessID == processId) {
      name = QString::fromWCharArray(entry.szExeFile);
      break;
    }
  }
  CloseHandle(snapshot);
  return name;
}

void Win32ForegroundProgram::poll() {
  HWND window = GetForegroundWindow();
  // No foreground window while focus moves between windows (or on the
  // secure desktop): keep the last known program rather than report none.
  if (!window) return;
  DWORD processId = 0;
  GetWindowThreadProcessId(window, &processId);
  if (processId == 0 || processId == processId_) return;
  const QString executable = executableOf(processId);
  if (executable.isEmpty()) return;  // not listed yet: look again next time
  processId_ = processId;
  if (executable == executable_) return;
  executable_ = executable;
  emit changed();
}
