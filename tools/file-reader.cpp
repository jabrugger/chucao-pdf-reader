#include "../src/pdf-source-process.h"
#include <shellapi.h>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int result = 2;
    if (argv && argc == 3 && std::wstring(argv[1]) == L"--pdf-source-service") result = pdfsource::Service(argv[2]);
    if (argv) LocalFree(argv);
    return result;
}
