// SPDX-License-Identifier: GPL-3.0-or-later
// CharacterLook: the wxl.character-look service in C++.
//
//     Service<CharacterLook> looks;
//     const WXL_LookChoice list[] = {{0, 1234}, {0, 5678}};
//     if (looks) looks->Set(WXL_LOOK_SUBJECT_CREATION, list, 2, "my-panel");

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/CharacterLook.h"

#include <cstring>

namespace wxl
{
    /// The retail customization choices of one character, set and read by subject, which the wxl-modern-m2 extension
    /// publishes (CharacterLook.h says what each call does). Absent when it is not installed. Every call is made on
    /// the main thread.
    class CharacterLook
    {
    public:
        CharacterLook() = default;
        explicit CharacterLook(const WXL_CharacterLookApi* api) : m_api(api) {}

        /// The C table.
        const WXL_CharacterLookApi* Table() const { return m_api; }

        /// Sets the list of a subject; the list's revision, 0 when nothing was set.
        uint32_t Set(uint64_t subject, const WXL_LookChoice* choices, uint32_t count, const char* who) const
        {
            return m_api->Set(subject, choices, count, who);
        }

        /// Forgets the list of a subject; its revision.
        uint32_t Clear(uint64_t subject, const char* who) const { return m_api->Clear(subject, who); }

        /// Forgets every list; how many subjects had one.
        uint32_t ClearAll(const char* who) const { return m_api->ClearAll(who); }

        /// The list of a subject as it was set, with the fate of each entry; the count of its entries (`out` may be
        /// null to count).
        uint32_t GetSet(uint64_t subject, WXL_LookEntry* out, uint32_t capacity) const
        {
            return m_api->GetSet(subject, out, capacity);
        }

        /// The whole look of the subject's character, one choice per option; the count (`out` may be null to count).
        uint32_t GetShown(uint64_t subject, WXL_LookChoice* out, uint32_t capacity) const
        {
            return m_api->GetShown(subject, out, capacity);
        }

        /// Where the subject is, in `out`; false when nothing was written.
        bool GetState(uint64_t subject, WXL_LookState& out) const
        {
            std::memset(&out, 0, sizeof out);
            return m_api->GetState(subject, &out, sizeof out) != 0;
        }

        /// Adds a listener of looks shown whole; its token, 0 when none could be added.
        uint32_t Listen(WXL_LookShownFn shown, void* user) const { return m_api->Listen(shown, user); }
        void Unlisten(uint32_t token) const { m_api->Unlisten(token); }

    private:
        const WXL_CharacterLookApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::CharacterLook>
{
    using Table                           = WXL_CharacterLookApi;
    static constexpr const char* kName    = WXL_CHARACTER_LOOK_API_NAME;
    static constexpr uint32_t    kVersion = WXL_CHARACTER_LOOK_API_VERSION;
};
