#pragma once

#include "FCMenuModel.h"
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

// In-memory Rust/UE5 deck text codec. Legacy Rust rows are unchanged.
// An explicit UE version is required for appended local IDs.
namespace FCRustDeckImport
{
    constexpr std::size_t MaxBytes = 64 * 1024;
    constexpr std::size_t MaxCards = 40;
    inline constexpr std::string_view UEHeader = "FRONTLINE_UE5_DECKS 2";
    enum class Format { LegacyRust, UE5V2 };

    inline bool UsesExpandedCards(const FCMenu::Profile& Data)
    {
        for(const auto& Group:Data.Rows) for(const auto& Deck:Group)
            for(int Id:Deck) if(FCExpanded::Known(Id)) return true;
        return false;
    }

    enum class Error
    {
        None, Oversize, InvalidUtf8, InvalidNumber, CardCount,
        GroupRange, SlotRange, ActiveFlag, RepeatedSlot, MultipleActiveSlots,
        HeadquartersCard, UnknownCard, DuplicateCard, Composition, Budget,
        MissingSlot, MissingActiveSlot, UnsupportedVersion, ExpandedNeedsHeader
    };

    struct Failure
    {
        Error Code = Error::None;
        std::size_t Line = 0;  // 1-based in source, 0 for file-wide/EOF errors.
        std::size_t Field = 0; // 1-based in row, 0 when it doesn't apply.
        int Group = -1;        // 0-based, -1 if unavailable.
        int Slot = -1;         // 0-based, -1 if unavailable.
    };

    struct Result
    {
        std::optional<FCMenu::Profile> Profile;
        Failure Problem;
        Format SourceFormat = Format::LegacyRust;
    };

    namespace Detail
    {
        inline bool ReadScalar(std::string_view Data, std::size_t& At, std::uint32_t& Cp)
        {
            const auto Lead = static_cast<unsigned char>(Data[At++]);
            if (Lead < 0x80) { Cp = Lead; return true; }
            unsigned More = 0, Min = 0;
            if (Lead >= 0xC2 && Lead <= 0xDF) { More = 1; Min = 0x80; Cp = Lead & 0x1F; }
            else if (Lead >= 0xE0 && Lead <= 0xEF) { More = 2; Min = 0x800; Cp = Lead & 0x0F; }
            else if (Lead >= 0xF0 && Lead <= 0xF4) { More = 3; Min = 0x10000; Cp = Lead & 0x07; }
            else return false;
            if (More > Data.size() - At) return false;
            for (unsigned I = 0; I < More; ++I)
            {
                const auto Trail = static_cast<unsigned char>(Data[At++]);
                if ((Trail & 0xC0) != 0x80) return false;
                Cp = (Cp << 6) | (Trail & 0x3F);
            }
            return Cp >= Min && Cp <= 0x10FFFF && !(Cp >= 0xD800 && Cp <= 0xDFFF);
        }

        // Unicode White_Space, matching Rust split_whitespace for UTF-8 input;
        // LF is accounted for separately by the record splitter.
        inline bool WhiteSpace(std::uint32_t Cp)
        {
            return (Cp >= 0x09 && Cp <= 0x0D) || Cp == 0x20 || Cp == 0x85 ||
                   Cp == 0xA0 || Cp == 0x1680 || (Cp >= 0x2000 && Cp <= 0x200A) ||
                   Cp == 0x2028 || Cp == 0x2029 || Cp == 0x202F || Cp == 0x205F || Cp == 0x3000;
        }

        inline bool ReadUnsigned(std::string_view Token, std::uint64_t& Out)
        {
            // Rust's usize permits a single optional plus, but not minus.
            if (!Token.empty() && Token.front() == '+') Token.remove_prefix(1);
            if (Token.empty()) return false;
            const auto* Begin = Token.data();
            const auto* End = Begin + Token.size();
            const auto Parsed = std::from_chars(Begin, End, Out, 10);
            return Parsed.ec == std::errc{} && Parsed.ptr == End;
        }

        inline Result Rejected(Error Code, std::size_t Line = 0, std::size_t Field = 0,
                               int Group = -1, int Slot = -1)
        {
            return {std::nullopt, {Code, Line, Field, Group, Slot}};
        }

        inline Error SemanticError(FCMenu::Reject Reject)
        {
            switch (Reject)
            {
                case FCMenu::Reject::None: return Error::None;
                case FCMenu::Reject::Count: return Error::CardCount;
                case FCMenu::Reject::UnknownID: return Error::UnknownCard;
                case FCMenu::Reject::Duplicate: return Error::DuplicateCard;
                case FCMenu::Reject::Composition: return Error::Composition;
                case FCMenu::Reject::Budget: return Error::Budget;
            }
            return Error::UnknownCard;
        }
    }

    inline Result Parse(std::string_view Data)
    {
        if (Data.size() > MaxBytes) return Detail::Rejected(Error::Oversize);
        constexpr std::string_view Bom = "\xEF\xBB\xBF";
        if (Data.substr(0, Bom.size()) == Bom) Data.remove_prefix(Bom.size());

        Format InputFormat = Format::LegacyRust;
        std::size_t LineNumber = 0;
        const auto FirstBreak = Data.find('\n');
        auto FirstLine = Data.substr(0,FirstBreak);
        if(!FirstLine.empty() && FirstLine.back()=='\r') FirstLine.remove_suffix(1);
        constexpr std::string_view Family = "FRONTLINE_UE5_DECKS";
        if(FirstLine.substr(0,Family.size())==Family)
        {
            if(FirstLine!=UEHeader)return Detail::Rejected(Error::UnsupportedVersion,1);
            InputFormat = Format::UE5V2;
            LineNumber = 1;
            if(FirstBreak==std::string_view::npos)Data={};
            else Data.remove_prefix(FirstBreak+1);
        }

        FCMenu::Profile Candidate;
        Candidate.Selected.fill(-1);
        std::array<std::array<bool, FCMenu::Slots>, FCMenu::Groups> Seen{};
        while (!Data.empty())
        {
            ++LineNumber;
            const std::size_t Newline = Data.find('\n');
            const std::string_view Line = Data.substr(0, Newline);
            if (Newline == std::string_view::npos) Data = {};
            else Data.remove_prefix(Newline + 1);

            constexpr std::size_t PrefixFields = 3;
            std::array<std::uint64_t, PrefixFields + MaxCards> Values{};
            std::size_t Count = 0, At = 0, Start = std::string_view::npos;
            for (;;)
            {
                const bool End = At == Line.size();
                const std::size_t Position = At;
                std::uint32_t Cp = 0;
                if (!End && !Detail::ReadScalar(Line, At, Cp))
                    return Detail::Rejected(Error::InvalidUtf8, LineNumber, Count + 1);
                if (End || Detail::WhiteSpace(Cp))
                {
                    if (Start != std::string_view::npos)
                    {
                        if (Count >= Values.size())
                            return Detail::Rejected(Error::CardCount, LineNumber, Count + 1);
                        if (!Detail::ReadUnsigned(Line.substr(Start, Position - Start), Values[Count]))
                            return Detail::Rejected(Error::InvalidNumber, LineNumber, Count + 1);
                        ++Count;
                        Start = std::string_view::npos;
                    }
                    if (End) break;
                }
                else if (Start == std::string_view::npos) Start = Position;
            }

            if (Count == 0) continue;
            if (Count < PrefixFields)
                return Detail::Rejected(Error::CardCount, LineNumber, Count + 1);
            if (Values[0] >= static_cast<std::uint64_t>(FCMenu::Groups))
                return Detail::Rejected(Error::GroupRange, LineNumber, 1);
            const int G = static_cast<int>(Values[0]);
            if (Values[1] >= static_cast<std::uint64_t>(FCMenu::Slots))
                return Detail::Rejected(Error::SlotRange, LineNumber, 2, G);
            const int S = static_cast<int>(Values[1]);
            if (Values[2] > 1) return Detail::Rejected(Error::ActiveFlag, LineNumber, 3, G, S);
            if (Seen[G][S]) return Detail::Rejected(Error::RepeatedSlot, LineNumber, 2, G, S);
            if (Values[2] == 1 && Candidate.Selected[G] != -1)
                return Detail::Rejected(Error::MultipleActiveSlots, LineNumber, 3, G, S);
            if (Count < PrefixFields + 6) return Detail::Rejected(Error::CardCount, LineNumber, 0, G, S);

            auto& Items = Candidate.Rows[G][S];
            Items.reserve(Count - PrefixFields);
            std::array<bool, FCExpanded::Capacity> CardsSeen{};
            for (std::size_t I = PrefixFields; I < Count; ++I)
            {
                if (Values[I] == 48)
                    return Detail::Rejected(Error::HeadquartersCard, LineNumber, I + 1, G, S);
                if (Values[I] >= CardsSeen.size() || !FCMenu::Known(static_cast<int>(Values[I])))
                    return Detail::Rejected(Error::UnknownCard, LineNumber, I + 1, G, S);
                const auto Id = static_cast<int>(Values[I]);
                if(InputFormat==Format::LegacyRust && FCExpanded::Known(Id))
                    return Detail::Rejected(Error::ExpandedNeedsHeader,LineNumber,I+1,G,S);
                if (CardsSeen[Id]) return Detail::Rejected(Error::DuplicateCard, LineNumber, I + 1, G, S);
                CardsSeen[Id] = true;
                Items.push_back(Id);
            }
            if (const auto Why = Detail::SemanticError(FCMenu::Validate(Items)); Why != Error::None)
                return Detail::Rejected(Why, LineNumber, 0, G, S);

            Seen[G][S] = true;
            if (Values[2] == 1) Candidate.Selected[G] = S;
        }

        for (int G = 0; G < FCMenu::Groups; ++G)
        {
            for (int S = 0; S < FCMenu::Slots; ++S)
                if (!Seen[G][S]) return Detail::Rejected(Error::MissingSlot, 0, 0, G, S);
            if (Candidate.Selected[G] == -1) return Detail::Rejected(Error::MissingActiveSlot, 0, 0, G);
        }
        return {std::move(Candidate), {}, InputFormat};
    }

    inline std::optional<std::string> Encode(const FCMenu::Profile& Data)
    {
        if(!FCMenu::Validate(Data))return std::nullopt;
        std::string Text;
        if(UsesExpandedCards(Data)){Text=UEHeader;Text.push_back('\n');}
        for(int G=0;G<FCMenu::Groups;++G)for(int S=0;S<FCMenu::Slots;++S){
            Text+=std::to_string(G)+" "+std::to_string(S)+(Data.Selected[G]==S?" 1":" 0");
            for(int Id:Data.Rows[G][S])Text+=" "+std::to_string(Id);
            Text.push_back('\n');
        }
        return Text.size()<=MaxBytes?std::optional<std::string>(std::move(Text)):std::nullopt;
    }

    // In-memory convenience only. The caller still owns transactional disk persistence.
    inline Failure ParseInto(std::string_view Data, FCMenu::Profile& InOut)
    {
        auto Imported = Parse(Data);
        if (Imported.Profile) InOut = std::move(*Imported.Profile);
        return Imported.Problem;
    }
}
