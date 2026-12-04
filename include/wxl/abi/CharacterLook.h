// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.character-look service: the retail customization choices of one character, set and read by another
// module. The wxl-modern-m2 extension publishes it; it draws the characters.
//
// A retail character (a chunked model whose race and sex the retail tables pair with a ChrModel) is drawn from one
// ChrCustomizationChoice per option of its ChrModel. Without this service those choices come from the client's five
// appearance bytes (ChrCustomizationConversion). With it, a module sets the list of one character, its "subject":
//
//   - WXL_LOOK_SUBJECT_CREATION (0): the character of the character creation screen (it has no GUID yet);
//   - a player's GUID: that character on the selection screen, in the world (the active player and any other
//     player), and in the interface's models made from it (paper doll, dress-up, portrait).
//
// A list is kept by subject, whether a character of that subject is drawn or not: set before the character's model
// exists, it is the look the model is made with.
//
// THE RULE OF A LIST (written once, in wxl-db2: wxl.appearance, ResolveGivenChoices)
//   An entry is left out, with its reason (WXL_LOOK_*), when
//     - its choice is in no table of the set                                   WXL_LOOK_UNKNOWN_CHOICE
//     - its choice's option is not an option of the character's ChrModel       WXL_LOOK_OTHER_MODEL
//       (another race or sex's choice; every entry, when the character changes race or sex)
//     - it names an option that is not its choice's                            WXL_LOOK_OPTION_MISMATCH
//     - a later entry names the same option (the last one wins)                WXL_LOOK_DUPLICATE_OPTION
//     - it needs another choice the look does not have                         WXL_LOOK_NEEDS_CHOICE
//       (ChrCustomizationReqChoice: an earring made for one shape of ears; one required choice at least of each
//       option the requirement names)
//   An entry that is kept is drawn as it is: its class, its requirement's kind, an achievement, a quest or an item
//   are NOT checked here (the server and the panel decide who may take a choice).
//   An option left without an entry (never named, or its entry left out) is decided as it is without this
//   service: by the client's five appearance bytes when they name a choice of it, by the class's own choice, else
//   by its first choice a new character may take. So an empty or absent list is exactly today's look, and a
//   partial list changes only the options it names.
//   The developer setting ForcedChoices is applied last, over the list, on the active player and the interface's
//   character models.
//
// WHEN A LIST CHANGES ON A CHARACTER ALREADY DRAWN
//   Its geosets, texture slots, face bones and skinned models are decided again together with its skin sheet,
//   composed off the main thread: the character keeps its former look until the new one is whole (no state in
//   between is drawn), then WXL_LOOK_STATE_READY is set and the listeners are called.
//   The last Set wins, without a queue of compositions: a list set again while a sheet is being made (a panel
//   that sets one list per entry hovered) drops that sheet's request. A composition not started yet is never
//   started; the one being composed is finished and thrown away (one worker composes, a sheet takes under 100
//   ms). A character has at most one composition waiting and the worker one in hand, so the last list is on
//   screen two compositions after it was set at the latest, however many were set meanwhile.
//   A choice that names another model (ChrCustomizationCondModel: an orc man's "Upright") needs the model made
//   again; a model is chosen when it is made. The service makes it again through the client's own path, at the
//   next frame: in the world as a forced display update does, on the creation screen as a change of sex does (the
//   character's facing is kept, the client's own; what a caller put on the model itself is lost, as after a change
//   of sex). On the selection screen, or with LookModelRebuild off, it does not: WXL_LOOK_STATE_MODEL_PENDING is
//   set, and the model is the right one at its next creation (a list set before the character is shown, as a
//   character enumeration's are, needs nothing).
//
// THE CREATION SCREEN'S CHARACTER
//   The client makes it again at each change of race, sex or class (SetSelectedRace, SetSelectedSex,
//   SetSelectedClass): when the native returns, GetState(WXL_LOOK_SUBJECT_CREATION) gives the new race, sex and
//   class, without WXL_LOOK_STATE_READY until the new character's first look is whole (the listeners are called
//   then, not at the change). The list is not forgotten: after a change of race or sex its entries are left out
//   (WXL_LOOK_OTHER_MODEL) and the character shows its bytes' look until a list of the new ChrModel is set; after
//   a change of class it still applies. Leaving the screen does not forget it either: Clear it.
//
// WHAT IS ANSWERED AT ONCE, AND WHAT WAITS
//   Set, Clear, GetSet, GetShown and GetState answer at once, in the call: an entry's fate and the look's choices
//   are worked out when asked, from the list as it is set and the character as it is (its race, sex, class and
//   five bytes), never from what is still on screen. A caller that sets a list and reads it back in the same
//   frame reads that list's fates. Only the drawing waits: WXL_LOOK_STATE_READY and the listeners.
//
// NOT IN THIS VERSION
//   A player's corpse keeps its own five bytes' look (its owner's list is not asked).
//
// Every function is called on the main thread (a script function, a packet handler, an event), at any time after
// the extensions have loaded, on a glue screen or in the world. Nothing here faults on an unknown subject or id.

#ifndef WXL_CHARACTER_LOOK_API_H
#define WXL_CHARACTER_LOOK_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_CHARACTER_LOOK_API_NAME    "wxl.character-look"
#define WXL_CHARACTER_LOOK_API_VERSION 1

/// The subject of the character creation screen's character.
#define WXL_LOOK_SUBJECT_CREATION 0ull

/// The most entries a list holds (a ChrModel has at most a few dozen options).
#define WXL_LOOK_MAX_CHOICES 64

/// One entry of a list: a ChrCustomizationChoice and the ChrCustomizationOption it is a choice of, as the retail
/// protocol and a character_customizations table carry them. `optionId` 0 stands for "the choice's own option".
typedef struct WXL_LookChoice
{
    uint32_t optionId;
    uint32_t choiceId;
} WXL_LookChoice;

/// What became of an entry (WXL_LookEntry::fate). The values are those of wxl.appearance's WXL_GIVEN_* (Appearance.h).
enum
{
    WXL_LOOK_KEPT             = 0, ///< drawn as it is
    WXL_LOOK_UNKNOWN_CHOICE   = 1,
    WXL_LOOK_OTHER_MODEL      = 2,
    WXL_LOOK_OPTION_MISMATCH  = 3,
    WXL_LOOK_DUPLICATE_OPTION = 4,
    WXL_LOOK_NEEDS_CHOICE     = 5,
    /// No retail character of the subject is drawn now: the entry is kept in the list, judged when one is.
    WXL_LOOK_NOT_JUDGED       = 255
};

/// An entry as it was set, and what the character drawn now makes of it.
typedef struct WXL_LookEntry
{
    uint32_t optionId;    ///< the choice's option (filled when the entry gave 0 and the choice is known)
    uint32_t choiceId;
    uint32_t fate;        ///< WXL_LOOK_*
    uint32_t shownChoice; ///< the choice its option is drawn with (the entry's own when kept; 0: no such option)
} WXL_LookEntry;

/// WXL_LookState::flags.
enum
{
    WXL_LOOK_STATE_SET           = 0x01, ///< a list is set for the subject
    WXL_LOOK_STATE_CHARACTER     = 0x02, ///< a character of the subject is drawn now
    /// That character is a retail one (the list applies to it). Without it the list is kept and not drawn (the
    /// stock model of a race the set has no ChrModel for, RetailCharacters off).
    WXL_LOOK_STATE_RETAIL        = 0x04,
    /// That character shows the look of `revision` whole: its geosets and its skin sheet are made from it. Also
    /// set for a subject no list was ever set for, once its character's first look is whole.
    WXL_LOOK_STATE_READY         = 0x08,
    /// ForcedChoices (developer) replaced one of the shown choices.
    WXL_LOOK_STATE_FORCED        = 0x10,
    /// The look names another model than the one drawn (a conditional model): right at the model's next creation.
    WXL_LOOK_STATE_MODEL_PENDING = 0x20
};

typedef struct WXL_LookState
{
    /// The revision of the subject's last Set or Clear (revisions are unique across subjects and only grow); 0
    /// when the subject was never set.
    uint32_t revision;
    /// The revision the character drawn shows whole; `revision` once ready.
    uint32_t shownRevision;
    uint32_t flags;      ///< WXL_LOOK_STATE_*
    uint32_t setCount;   ///< the entries of the list
    uint32_t keptCount;  ///< those drawn as they are, on the character drawn (0 without one)
    uint32_t chrModel;   ///< the ChrModel of the character drawn, 0 without one
    /// Of the character drawn (0 without one). The creation screen's: the race, sex and class chosen there (the
    /// screen makes its character again at each change of them, the class from its selected class), those the
    /// client's character creation request carries.
    uint32_t race, sex, classId;
} WXL_LookState;

/// Called on the main thread when a character of `subject` shows a look whole (its geosets decided and its skin
/// sheet on its model): the first time it does, then each time the revision it shows changes. `revision` is the one
/// it shows (WXL_LookState::shownRevision). An item put on or an appearance byte changed, at the same revision, is
/// not told. The interface's copies of a character (a dress-up frame's) are not told either.
typedef void(__cdecl* WXL_LookShownFn)(uint64_t subject, uint32_t revision, void* user);

typedef struct WXL_CharacterLookApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// Sets the list of a subject, in place of the one it had: `count` entries (at most WXL_LOOK_MAX_CHOICES), one
    /// per option, any order. Copied. `who` names the caller in the log (a short constant text; may be null).
    /// Every character of the subject drawn now takes it (see the top of this file); with none drawn, it is kept
    /// for the next. A `count` of 0 is Clear. A list equal to the one set (the same entries in the same order)
    /// changes nothing: no character is composed again, and the revision returned is the current one.
    /// @return the list's revision; 0 when nothing was set (`choices` null, `count` past the maximum, the service off).
    uint32_t(__cdecl* Set)(uint64_t subject, const WXL_LookChoice* choices, uint32_t count, const char* who);

    /// Forgets the list of a subject: its characters fall back on the client's five appearance bytes. A subject
    /// of no list is left as it is (its revision returned, 0 when it never had one).
    /// @return the subject's revision; 0 also when the service is off.
    uint32_t(__cdecl* Clear)(uint64_t subject, const char* who);

    /// Forgets every list, the creation screen's and every module's: for a module that owns them all. A module
    /// that shares the service forgets its own subjects with Clear. Characters drawn now fall back on their bytes.
    /// @return how many subjects had a list.
    uint32_t(__cdecl* ClearAll)(const char* who);

    /// The list of a subject as it was set and nothing else (no choice of the bytes, of a default or of
    /// ForcedChoices), in the order it was set, each entry with what the subject's character makes of it, judged in
    /// this call (WXL_LOOK_NOT_JUDGED without a retail character). Written to `out` (at most `capacity`; `out`
    /// may be null to count). @return the count of the list's entries, 0 when none is set.
    uint32_t(__cdecl* GetSet)(uint64_t subject, WXL_LookEntry* out, uint32_t capacity);

    /// The whole look of the subject's character: one choice per option of its ChrModel, in the ChrModel's option
    /// order (not by id), from the list, the bytes, the defaults and ForcedChoices, worked out in this call (it is
    /// what is on screen once WXL_LOOK_STATE_READY). Also for a subject of no list (its bytes' look). An option
    /// may have none (no choice of it is open to a new character). Written to `out` (at most `capacity`; may be
    /// null to count). @return the count, 0 without a retail character of the subject.
    uint32_t(__cdecl* GetShown)(uint64_t subject, WXL_LookChoice* out, uint32_t capacity);

    /// Where the subject is. `outSize` is sizeof(WXL_LookState) as the caller knows it: no more is written.
    /// @return nonzero when `out` was filled (always, for any subject, while the service is on).
    int(__cdecl* GetState)(uint64_t subject, WXL_LookState* out, uint32_t outSize);

    /// Adds a listener of looks shown whole (at most 16). @return its token, 0 when none could be added.
    uint32_t(__cdecl* Listen)(WXL_LookShownFn shown, void* user);
    void(__cdecl* Unlisten)(uint32_t token);
} WXL_CharacterLookApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_CHARACTER_LOOK_API_H
