// MIFARE.cpp : このファイルには 'main' 関数が含まれています。プログラム実行の開始と終了がそこで行われます。
//

// WriteEmployeeCard.cpp
#include <iostream>
#include <locale>
#include "..\OTEAUXEQ\MifarePcsc.h"

// セクタ1のブロック構成
constexpr BYTE BLOCK_EMP_ID = 4;      // 16バイト
constexpr BYTE BLOCK_DEPT_1 = 5;      // 16バイト (所属前半)
constexpr BYTE BLOCK_DEPT_2 = 6;      // 16バイト (所属後半)

int main() {
#if 1 //MIFARE 社員情報書き出しツール
    // コンソールで日本語入出力を行うためのロケール設定
    std::locale::global(std::locale(""));

    try {
        std::wstring empId, dept;
        std::wcout << L"=== MIFARE 社員情報書き込みツール ===" << std::endl;
        std::wcout << L"社員IDを入力してください (最大16バイト): ";
        std::getline(std::wcin, empId);

        std::wcout << L"所属を入力してください (UTF-8で最大32バイト / 日本語約10文字): ";
        std::getline(std::wcin, dept);

        // 事前にバイト長変換・チェック
        auto idBytes = CardStringUtil::ToFixedUtf8Bytes(empId, 16);
        auto deptBytes = CardStringUtil::ToFixedUtf8Bytes(dept, 32);

        std::vector<BYTE> deptBlock1(deptBytes.begin(), deptBytes.begin() + 16);
        std::vector<BYTE> deptBlock2(deptBytes.begin() + 16, deptBytes.end());

        MifarePcsc reader;
        std::wstring readerName = reader.FindReader();
        std::wcout << L"\n使用リーダー: " << readerName << std::endl;
        std::wcout << L"MIFAREカードをリーダーにかざしてください..." << std::endl;

        reader.WaitForCardPresent();
        reader.Connect();

        auto uid = reader.GetUid();
        std::wcout << L"カード検出 UID: " << CardStringUtil::BytesToHexString(uid) << std::endl;

        // デフォルトキー (FF FF FF FF FF FF) をロードしてセクタ1(ブロック4)を認証
        const std::vector<BYTE> defaultKey = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
        reader.LoadKey(defaultKey, 0x00);
        reader.AuthenticateBlock(BLOCK_EMP_ID, 0x60, 0x00); // Key Aで認証

        // 同じセクタ1内なので1回の認証でブロック4, 5, 6すべて書き込み可能
        reader.WriteBlock(BLOCK_EMP_ID, idBytes);
        reader.WriteBlock(BLOCK_DEPT_1, deptBlock1);
        reader.WriteBlock(BLOCK_DEPT_2, deptBlock2);

        // 書き込みベリファイ（読み戻しチェック）
        auto verifyId = reader.ReadBlock(BLOCK_EMP_ID);
        auto verifyDept1 = reader.ReadBlock(BLOCK_DEPT_1);
        auto verifyDept2 = reader.ReadBlock(BLOCK_DEPT_2);

        if (verifyId == idBytes && verifyDept1 == deptBlock1 && verifyDept2 == deptBlock2) {
            std::wcout << L"\n[成功] 社員情報の書き込みと検証が完了しました！" << std::endl;
        }
        else {
            std::wcerr << L"\n[警告] 書き込んだデータと読み戻したデータが一致しません。" << std::endl;
        }

        reader.Disconnect();
    }
    catch (const std::exception& ex) {
        std::cerr << "\n[エラー] " << ex.what() << std::endl;
        return 1;
    }

    return 0;
#else       //MIFARE 社員情報読み出しツール
    std::locale::global(std::locale(""));

    try {
        std::wcout << L"=== MIFARE 社員情報読み出しツール ===" << std::endl;

        MifarePcsc reader;
        std::wstring readerName = reader.FindReader();
        std::wcout << L"使用リーダー: " << readerName << std::endl;
        std::wcout << L"MIFAREカードをリーダーにかざしてください..." << std::endl;

        // カードが置かれるまで待機して接続
        reader.WaitForCardPresent();
        reader.Connect();

        auto uid = reader.GetUid();
        std::wcout << L"\nカード検出 UID: " << CardStringUtil::BytesToHexString(uid) << std::endl;

        // デフォルトキーでセクタ1を認証
        const std::vector<BYTE> defaultKey = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
        reader.LoadKey(defaultKey, 0x00);
        reader.AuthenticateBlock(BLOCK_EMP_ID, 0x60, 0x00);

        // データ読み出し
        auto idBytes    = reader.ReadBlock(BLOCK_EMP_ID);
        auto deptBytes1 = reader.ReadBlock(BLOCK_DEPT_1);
        auto deptBytes2 = reader.ReadBlock(BLOCK_DEPT_2);

        std::vector<BYTE> deptBytes;
        deptBytes.insert(deptBytes.end(), deptBytes1.begin(), deptBytes1.end());
        deptBytes.insert(deptBytes.end(), deptBytes2.begin(), deptBytes2.end());

        std::wstring empId = CardStringUtil::FromFixedUtf8Bytes(idBytes);
        std::wstring dept = CardStringUtil::FromFixedUtf8Bytes(deptBytes);

        std::wcout << L"----------------------------------------" << std::endl;
        std::wcout << L"社員ID : " << empId << std::endl;
        std::wcout << L"所　属 : " << dept << std::endl;
        std::wcout << L"----------------------------------------" << std::endl;

        reader.Disconnect();
    }
    catch (const std::exception& ex) {
        std::cerr << "\n[エラー] " << ex.what() << std::endl;
        return 1;
    }

    return 0;
#endif
}