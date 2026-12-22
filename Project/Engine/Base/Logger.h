#pragma once
#include <string>
#include <Windows.h>

namespace Engine{

#pragma comment(lib, "Dbghelp.lib")

// ログの出力と、クラッシュ時のダンプファイルの書き出しを行うクラス(状態を持たないため、関数はすべて static にする)
class Logger{
public:
    // Visual Studioの出力ウィンドウにメッセージを出す
    static void Log(const std::string& message);

    // 例外が起きたときの状態をダンプファイル(./Dumps/)に書き出す(SetUnhandledExceptionFilterに登録して使う)
    static LONG WINAPI ExportDump(EXCEPTION_POINTERS* exception);
};

} // namespace Engine
