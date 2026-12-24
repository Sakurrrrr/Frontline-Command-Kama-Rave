#include "FCRustDeckFile.h"
#include "FCRustDeckImport.h"

#if PLATFORM_WINDOWS

#include "Misc/Paths.h"
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <commdlg.h>
THIRD_PARTY_INCLUDES_END

namespace
{
    struct FScopedDeckFile
    {
        explicit FScopedDeckFile(HANDLE InHandle): Handle(InHandle) {}
        ~FScopedDeckFile() { if (Valid()) ::CloseHandle(Handle); }
        FScopedDeckFile(const FScopedDeckFile&) = delete;
        FScopedDeckFile& operator=(const FScopedDeckFile&) = delete;
        bool Valid() const { return Handle != INVALID_HANDLE_VALUE; }
        HANDLE Handle;
    };

    bool IsLocalDosPath(const FString& Path)
    {
        if (Path.Len() < 4 || Path[1] != TEXT(':') || Path[2] != TEXT('\\')) return false;
        const TCHAR Letter = FChar::ToUpper(Path[0]);
        if (Letter < TEXT('A') || Letter > TEXT('Z')) return false;
        // No UNC, namespace paths, alternate streams, or alternate separators.
        for (int32 I=3; I<Path.Len(); ++I)
            if (Path[I] == TEXT(':') || Path[I] == TEXT('/')) return false;
        const FString Root = Path.Left(3);
        const auto Kind = ::GetDriveTypeW(*Root);
        return Kind == DRIVE_FIXED || Kind == DRIVE_REMOVABLE || Kind == DRIVE_CDROM || Kind == DRIVE_RAMDISK;
    }

    bool NoRedirectingComponents(const FString& Path)
    {
        // Reject NTFS junctions, symbolic links and cloud placeholders before opening.
        int32 Start = 3;
        for (int32 I = Start; I <= Path.Len(); ++I)
        {
            if (I != Path.Len() && Path[I] != TEXT('\\')) continue;
            const FString Part = Path.Mid(Start, I - Start);
            if (Part.IsEmpty() || Part == TEXT(".") || Part == TEXT("..")) return false;
            const FString Prefix = Path.Left(I);
            const auto Attr = ::GetFileAttributesW(*Prefix);
            if (Attr == INVALID_FILE_ATTRIBUTES || (Attr & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
            const bool bDirectory = (Attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (bDirectory != (I != Path.Len())) return false;
            Start = I + 1;
        }
        return true;
    }
}

FCRustDeckFile::EResult FCRustDeckFile::PickAndRead(void* ParentWindow, TArray<uint8>& Out)
{
    Out.Reset();
    if (!ParentWindow) return EResult::Unavailable;
    TArray<TCHAR> PathBuffer;
    PathBuffer.SetNumZeroed(32768);
    OPENFILENAMEW Dialog{};
    Dialog.lStructSize = static_cast<DWORD>(sizeof(Dialog));
    Dialog.hwndOwner = static_cast<HWND>(ParentWindow);
    Dialog.lpstrFile = PathBuffer.GetData();
    Dialog.nMaxFile = static_cast<DWORD>(PathBuffer.Num());
    Dialog.lpstrFilter = TEXT("Frontline decks (*.txt)\0*.txt\0");
    Dialog.lpstrTitle = TEXT("Выбрать файл колод Rust или UE5");
    Dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER |
        OFN_NOCHANGEDIR | OFN_NODEREFERENCELINKS | OFN_DONTADDTORECENT | OFN_HIDEREADONLY;
    if (!::GetOpenFileNameW(&Dialog))
        return ::CommDlgExtendedError() == 0 ? EResult::Cancelled : EResult::DialogError;

    const FString Path(PathBuffer.GetData());
    if (!FPaths::GetExtension(Path).Equals(TEXT("txt"), ESearchCase::IgnoreCase) ||
        !IsLocalDosPath(Path) || !NoRedirectingComponents(Path)) return EResult::NotLocalText;

    const FScopedDeckFile File(::CreateFileW(*Path, GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (!File.Valid() || ::GetFileType(File.Handle) != FILE_TYPE_DISK) return EResult::ReadError;
    BY_HANDLE_FILE_INFORMATION Info{};
    if (!::GetFileInformationByHandle(File.Handle, &Info) ||
        (Info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        return EResult::ReadError;

    const DWORD Length = ::GetFinalPathNameByHandleW(File.Handle, PathBuffer.GetData(),
        static_cast<DWORD>(PathBuffer.Num()), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (!Length || Length >= static_cast<DWORD>(PathBuffer.Num()) ||
        !FString(PathBuffer.GetData()).StartsWith(TEXT("\\\\?\\")) ||
        !IsLocalDosPath(FString(PathBuffer.GetData() + 4)))
        return EResult::NotLocalText;

    LARGE_INTEGER Size{};
    if (!::GetFileSizeEx(File.Handle, &Size) || Size.QuadPart < 0) return EResult::ReadError;
    if (Size.QuadPart > static_cast<int64>(FCRustDeckImport::MaxBytes)) return EResult::TooLarge;
    Out.SetNumUninitialized(static_cast<int32>(Size.QuadPart));
    if (Out.IsEmpty()) return EResult::Read;
    DWORD Read = 0;
    if (!::ReadFile(File.Handle, Out.GetData(), static_cast<DWORD>(Out.Num()), &Read, nullptr) ||
        Read != static_cast<DWORD>(Out.Num()))
    {
        Out.Reset();
        return EResult::ReadError;
    }
    return EResult::Read;
}

#include "Windows/HideWindowsPlatformTypes.h"

#else

FCRustDeckFile::EResult FCRustDeckFile::PickAndRead(void*, TArray<uint8>& Out)
{
    Out.Reset();
    return EResult::Unavailable;
}

#endif
