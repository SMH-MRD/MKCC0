#pragma once
// MifarePcsc.hpp
#pragma once
#include <windows.h>
#include <winscard.h>
#include <string>
#include <vector>
#include <stdexcept>
#include <sstream>
#include <iomanip>
#include <cstring>

#pragma comment(lib, "winscard.lib")

class MifarePcsc {// MIFAREカードをPC/SC経由で操作するクラス
public:
    SCARDCONTEXT hContext_ = 0;
    SCARDHANDLE hCard_ = 0;
    DWORD dwActiveProtocol_ = 0;
    std::wstring readerName_;

    // APDU送受信のヘルパー
    //APDU（Application Protocol Data Unit：アプリケーション・プロトコル・データ・ユニット）とは、
    // ICカード（スマートカード）とカードリーダー（端末）の間でやり取りされる通信データの
    // 「標準フォーマット（電文）」のことです。

    std::vector<BYTE> TransmitApdu(const std::vector<BYTE>& cmd) {
        BYTE recvBuf[258] = {};
        DWORD recvLen = sizeof(recvBuf);
        const SCARD_IO_REQUEST* pioSendPci =
            (dwActiveProtocol_ == SCARD_PROTOCOL_T0) ? SCARD_PCI_T0 : SCARD_PCI_T1;

        LONG res = SCardTransmit(
            hCard_, pioSendPci, cmd.data(), static_cast<DWORD>(cmd.size()),
            nullptr, recvBuf, &recvLen);

        if (res != SCARD_S_SUCCESS) {
            throw std::runtime_error("SCardTransmit failed. Error: 0x" + ToHex(res));
        }
        if (recvLen < 2) {
            throw std::runtime_error("Invalid APDU response length.");
        }

		BYTE sw1 = recvBuf[recvLen - 2];//処理結果のステータスワードSW1
		BYTE sw2 = recvBuf[recvLen - 1];//処理結果のステータスワードSW2
        if (sw1 != 0x90 || sw2 != 0x00) {
            std::ostringstream oss;
            oss << "APDU Error SW1SW2=" << std::hex << std::uppercase
                << std::setw(2) << std::setfill('0') << (int)sw1
                << std::setw(2) << std::setfill('0') << (int)sw2;
            throw std::runtime_error(oss.str());
        }

        // SW1, SW2 を除いたデータ部を返す
        return std::vector<BYTE>(recvBuf, recvBuf + recvLen - 2);
    }

    static std::string ToHex(LONG val) {
        std::ostringstream oss;
        oss << std::hex << std::uppercase << val;
        return oss.str();
    }

public:
    MifarePcsc() {
        LONG res = SCardEstablishContext(SCARD_SCOPE_USER, nullptr, nullptr, &hContext_);
        if (res != SCARD_S_SUCCESS) {
            throw std::runtime_error("SCardEstablishContext failed. Error: 0x" + ToHex(res));
        }
    }

    ~MifarePcsc() {
        Disconnect();
        if (hContext_) {
            SCardReleaseContext(hContext_);
            hContext_ = 0;
        }
    }

    // コピー禁止
    MifarePcsc(const MifarePcsc&) = delete;
    MifarePcsc& operator=(const MifarePcsc&) = delete;

    // 接続されているリーダーを検索して選択（USB-NFC4Aを優先、なければ先頭）
    std::wstring FindReader() {
        LPWSTR mszReaders = nullptr;
        DWORD dwReaders = SCARD_AUTOALLOCATE;

        LONG res = SCardListReadersW(hContext_, nullptr, (LPWSTR)&mszReaders, &dwReaders);
        if (res == SCARD_E_NO_READERS_AVAILABLE || res != SCARD_S_SUCCESS) {
            throw std::runtime_error("カードリーダーが見つかりません。USB接続とドライバを確認してください。");
        }

        std::vector<std::wstring> readers;
        LPWSTR p = mszReaders;
        while (*p != L'\0') {
            readers.emplace_back(p);
            p += wcslen(p) + 1;
        }
        SCardFreeMemory(hContext_, mszReaders);

        if (readers.empty()) {
            throw std::runtime_error("利用可能なリーダーがありません。");
        }

        // I-O DATA USB-NFC4A (またはCIR系ドライバ名) を優先検索
        readerName_ = readers[0];
        for (const auto& r : readers) {
            if (r.find(L"NFC4") != std::wstring::npos || r.find(L"CIR") != std::wstring::npos) {
                readerName_ = r;
                break;
            }
        }
        return readerName_;
    }

    // カードがかざされるまで待機する
    void WaitForCardPresent() {
        if (readerName_.empty()) FindReader();

        SCARD_READERSTATEW state{};
        state.szReader = readerName_.c_str();
        state.dwCurrentState = SCARD_STATE_UNAWARE;

        // 現在の状態を取得
        LONG res = SCardGetStatusChangeW(hContext_, 0, &state, 1);
        if (res != SCARD_S_SUCCESS) {
            throw std::runtime_error("SCardGetStatusChangeW failed.");
        }

        // まだカードが置かれていない場合は置かれるまで待機
        while ((state.dwEventState & SCARD_STATE_PRESENT) == 0) {
            state.dwCurrentState = state.dwEventState;
            res = SCardGetStatusChangeW(hContext_, INFINITE, &state, 1);
            if (res != SCARD_S_SUCCESS) {
                throw std::runtime_error("カード待機中にエラーが発生しました。");
            }
        }
    }
    // カードがリーダーから離されるまで待機する（Ctrl+C等で中断された場合は false）
    bool WaitForCardRemoved() {
        if (readerName_.empty()) FindReader();

        SCARD_READERSTATEW state{};
        state.szReader = readerName_.c_str();
        state.dwCurrentState = SCARD_STATE_UNAWARE;

        // まず現在の状態を取得（タイムアウト0ですぐ返る）
        LONG res = SCardGetStatusChangeW(hContext_, 0, &state, 1);
        if (res == SCARD_E_CANCELLED) return false;
        if (res != SCARD_S_SUCCESS) {
            throw std::runtime_error("SCardGetStatusChangeW failed. Error: 0x" + ToHex(res));
        }

        // カードが存在するフラグ (SCARD_STATE_PRESENT) が消えるまで待機
        while ((state.dwEventState & SCARD_STATE_PRESENT) != 0) {
            state.dwCurrentState = state.dwEventState;
            res = SCardGetStatusChangeW(hContext_, INFINITE, &state, 1);
            if (res == SCARD_E_CANCELLED) {
                return false; // Cancel() により待機が中断された
            }
            if (res != SCARD_S_SUCCESS) {
                throw std::runtime_error("カード離脱待機中にエラーが発生しました。Error: 0x" + ToHex(res));
            }
        }
        return true;
    }

    // カードへ接続
    void Connect() {
        if (readerName_.empty()) FindReader();
        Disconnect();

        LONG res = SCardConnectW(
            hContext_, readerName_.c_str(),
            SCARD_SHARE_SHARED,
            SCARD_PROTOCOL_T0 | SCARD_PROTOCOL_T1,
            &hCard_, &dwActiveProtocol_);

        if (res != SCARD_S_SUCCESS) {
            throw std::runtime_error("カードへの接続に失敗しました。Error: 0x" + ToHex(res));
        }
    }

    void Disconnect() {
        if (hCard_) {
            SCardDisconnect(hCard_, SCARD_LEAVE_CARD);
            hCard_ = 0;
        }
    }

    // カードのUIDを取得 (FF CA 00 00 00)
    std::vector<BYTE> GetUid() {
        return TransmitApdu({ 0xFF, 0xCA, 0x00, 0x00, 0x00 });
    }

    // リーダーの揮発性メモリスロット0に認証キー(6バイト)をロード (FF 82)
    void LoadKey(const std::vector<BYTE>& key6Bytes, BYTE keySlot = 0x00) {
        if (key6Bytes.size() != 6) {
            throw std::invalid_argument("MIFAREキーは6バイトである必要があります。");
        }
        std::vector<BYTE> cmd = { 0xFF, 0x82, 0x00, keySlot, 0x06 };
        cmd.insert(cmd.end(), key6Bytes.begin(), key6Bytes.end());
        TransmitApdu(cmd);
    }

    // 指定ブロックを認証 (FF 86)
    // keyType: 0x60 = Key A, 0x61 = Key B
    void AuthenticateBlock(BYTE blockNo, BYTE keyType = 0x60, BYTE keySlot = 0x00) {
        std::vector<BYTE> cmd = {
            0xFF, 0x86, 0x00, 0x00, 0x05,
            0x01, 0x00, blockNo, keyType, keySlot
        };
        TransmitApdu(cmd);
    }

    // 1ブロック(16バイト)を読み出す (FF B0)
    std::vector<BYTE> ReadBlock(BYTE blockNo) {
        return TransmitApdu({ 0xFF, 0xB0, 0x00, blockNo, 0x10 });
    }

    // 1ブロック(16バイト)へ書き込む (FF D6)
    void WriteBlock(BYTE blockNo, const std::vector<BYTE>& data16Bytes) {
        // 安全ガード：ブロック0とセクタトレーラ(4の倍数+3)への書き込みを禁止
        if (blockNo == 0 || (blockNo % 4) == 3) {
            throw std::invalid_argument("システムブロック(ブロック0またはセクタトレーラ)への書き込みは保護されています。");
        }
        if (data16Bytes.size() != 16) {
            throw std::invalid_argument("MIFARE Classicの書き込みデータは16バイト固定です。");
        }

        std::vector<BYTE> cmd = { 0xFF, 0xD6, 0x00, blockNo, 0x10 };
        cmd.insert(cmd.end(), data16Bytes.begin(), data16Bytes.end());
        TransmitApdu(cmd);
    }
};

// 現在日時文字列を取得 (Win32 API)
std::wstring GetCurrentTimeString() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t buf[32];
    swprintf_s(buf, L"%04d/%02d/%02d %02d:%02d:%02d",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}

// 文字列変換ユーティリティ (std::wstring <-> UTF-8固定長バイト配列)
namespace CardStringUtil {
	inline std::vector<BYTE> ToFixedUtf8Bytes(const std::wstring& wstr, size_t maxBytes) {//wstringをUTF-8に変換し、最大バイト数に収まるように固定長バイト配列を返す
        if (wstr.empty()) {
            return std::vector<BYTE>(maxBytes, 0x00);
        }
        int utf8Len = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
        if (utf8Len <= 0) {
            throw std::runtime_error("UTF-8への変換に失敗しました。");
        }
        // NULL終端を除いた実文字バイト数で判定（全容量をデータに使う場合は <= maxBytes）
        if (static_cast<size_t>(utf8Len - 1) > maxBytes) {
            throw std::runtime_error("入力文字列が最大バイト数を超えています。");
        }

        std::vector<BYTE> utf8Buf(utf8Len);
        WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, reinterpret_cast<LPSTR>(utf8Buf.data()), utf8Len, nullptr, nullptr);

        std::vector<BYTE> result(maxBytes, 0x00);
        size_t copyLen = (std::min)(maxBytes, static_cast<size_t>(utf8Len - 1));
        std::memcpy(result.data(), utf8Buf.data(), copyLen);
        return result;
    }

    inline std::wstring FromFixedUtf8Bytes(const std::vector<BYTE>& bytes) {
        // 最初の0x00までを文字列長とする
        size_t len = 0;
        while (len < bytes.size() && bytes[len] != 0x00) {
            ++len;
        }
        if (len == 0) return L"";

        int wLen = MultiByteToWideChar(CP_UTF8, 0, reinterpret_cast<LPCSTR>(bytes.data()), static_cast<int>(len), nullptr, 0);
        if (wLen <= 0) {
            return L"(デコードエラー)";
        }
        std::wstring result(wLen, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, reinterpret_cast<LPCSTR>(bytes.data()), static_cast<int>(len), &result[0], wLen);
        return result;
    }

    inline std::wstring BytesToHexString(const std::vector<BYTE>& bytes) {
        std::wostringstream oss;
        for (size_t i = 0; i < bytes.size(); ++i) {
            if (i > 0) oss << L":";
            oss << std::hex << std::uppercase << std::setw(2) << std::setfill(L'0') << bytes[i];
        }
        return oss.str();
    }
}