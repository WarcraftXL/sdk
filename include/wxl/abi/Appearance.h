// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.appearance service: model appearance recipes from the character and creature tables. The wxl-db2 extension
// publishes it.

#ifndef WXL_APPEARANCE_API_H
#define WXL_APPEARANCE_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_APPEARANCE_API_NAME    "wxl.appearance"
#define WXL_APPEARANCE_API_VERSION 1

/// One texture for a texture slot the model leaves to the runtime.
typedef struct WXL_TextureLayer
{
    uint32_t textureType; ///< the model's texture-slot number
    uint32_t layer;       ///< paint order within the slot, lowest first
    uint32_t blendMode;
    uint32_t sectionMask; ///< the regions of the slot's layout it covers
    uint32_t materialResourceId; ///< resolve with wxl.fdid ResolveMaterialTexture
} WXL_TextureLayer;

/// A model skinned to the same skeleton and drawn with the main one (hair, horns, tusks).
typedef struct WXL_AttachedModel
{
    uint32_t fileDataId;
    uint32_t geoset; ///< the geoset it counts as for visibility
} WXL_AttachedModel;

/// Everything needed to draw one appearance. The arrays belong to the service and stay valid until
/// the calling thread's next Build call: copy them to keep them longer.
typedef struct WXL_Recipe
{
    uint32_t modelFileDataId;
    uint32_t skeletonFileDataId; ///< 0 when the model has no separate skeleton
    uint32_t textureLayoutId;    ///< the sheet layout the layers address

    const uint16_t* geosets; ///< final submesh ids: group * 100 + value
    uint32_t        geosetCount;

    const WXL_TextureLayer* layers;
    uint32_t                layerCount;

    const WXL_AttachedModel* attached;
    uint32_t                 attachedCount;

    /// Every geoset a choice of the recipe's options names, shown or not (sorted). A geoset listed
    /// here and not in `geosets` is one the recipe hides; one in neither is left to the caller.
    const uint16_t* governedGeosets;
    uint32_t        governedCount;
} WXL_Recipe;

/// A look's bone set (ChrCustomizationBoneSet): a file of bone matrices (.bone: bone ids and a matrix each, the
/// pose of one variation of the model's sequence 808) and the model those bones are the bones of.
typedef struct WXL_BoneSet
{
    uint32_t boneFileDataId;
    uint32_t modelFileDataId;
    uint32_t choiceId; ///< the ChrCustomizationChoice naming it
} WXL_BoneSet;

/// A change a look makes to its items' geosets (ChrCustItemGeoModify): in the geoset group `geosetType`, an item's
/// geoset value `original` is shown as `replacement`.
typedef struct WXL_ItemGeoModify
{
    uint32_t geosetType;
    uint32_t original;
    uint32_t replacement;
} WXL_ItemGeoModify;

/// The targets of a ChrCustomizationElement, in the order of WXL_LookExtras::elements.
enum
{
    WXL_ELEMENT_GEOSET,
    WXL_ELEMENT_SKINNED_MODEL,
    WXL_ELEMENT_MATERIAL,
    WXL_ELEMENT_BONE_SET,
    WXL_ELEMENT_COND_MODEL,
    WXL_ELEMENT_DISPLAY_INFO,
    WXL_ELEMENT_ITEM_GEO_MODIFY,
    WXL_ELEMENT_VOICE,
    WXL_ELEMENT_ANIM_KIT,
    WXL_ELEMENT_PARTICLE_COLOR,
    WXL_ELEMENT_GEO_COMPONENT_LINK,
    WXL_ELEMENT_KINDS
};

/// What a look's choices name beside its geosets, texture layers and attached models (WXL_Recipe). The arrays belong
/// to the service and stay valid until the calling thread's next ExtrasForCharacter call.
typedef struct WXL_LookExtras
{
    /// The look's elements by target (an element of a related choice not taken is not counted).
    uint32_t elements[WXL_ELEMENT_KINDS];
    /// The elements whose target row the set lacks (a bone set, item change or model no deployed row describes).
    uint32_t missingRows;

    const WXL_BoneSet* boneSets;
    uint32_t           boneSetCount;

    const WXL_ItemGeoModify* itemGeoModifies;
    uint32_t                 itemGeoModifyCount;

    /// The model a choice of the look draws the character with instead of its ChrModel's
    /// (ChrCustomizationCondModel): its CreatureModelData id and that row's file, 0 when none.
    uint32_t condModelCreatureModelDataId;
    uint32_t condModelFileDataId;
} WXL_LookExtras;

/// One region of a composited sheet, in the sheet's pixels. UVs normalise against the layout's own
/// size (LayoutSize), not against the sections.
typedef struct WXL_TextureSection
{
    uint32_t sectionType;
    uint32_t x, y, width, height;
    uint32_t overlapMask;
} WXL_TextureSection;

/// One customization option of a model (skin, face, hair...).
typedef struct WXL_ChrOption
{
    uint32_t id;
    uint32_t optionType;
    uint32_t orderIndex;
    uint32_t flags;
} WXL_ChrOption;

/// One choice of an option; recipes are built from choice ids.
typedef struct WXL_ChrChoice
{
    uint32_t id;
    uint32_t orderIndex;
    uint32_t uiOrderIndex;
    uint32_t flags;
    uint32_t swatchColor;
} WXL_ChrChoice;

/// What became of a choice given for one character (WXL_GivenChoice::fate, ResolveGivenChoices).
enum
{
    WXL_GIVEN_KEPT             = 0, ///< in the look as it is
    WXL_GIVEN_UNKNOWN_CHOICE   = 1, ///< no ChrCustomizationChoice of that id in the set
    WXL_GIVEN_OTHER_MODEL      = 2, ///< its option is not one of the race and sex's ChrModel
    WXL_GIVEN_OPTION_MISMATCH  = 3, ///< the option given with it is not its own
    WXL_GIVEN_DUPLICATE_OPTION = 4, ///< a later given choice names the same option (the last one wins)
    WXL_GIVEN_NEEDS_CHOICE     = 5  ///< it needs a choice the look does not have (ChrCustomizationReqChoice)
};

/// A choice given for one character, and what the look makes of it.
typedef struct WXL_GivenChoice
{
    uint32_t optionId;    ///< in: the choice's ChrCustomizationOption, or 0 for its own; out: its own when known
    uint32_t choiceId;    ///< in
    uint32_t fate;        ///< out: WXL_GIVEN_*
    uint32_t shownChoice; ///< out: the choice its option has in the look (its own when kept; 0: no such option)
} WXL_GivenChoice;

/// The rule an entry of a player's list (an option and the choice taken for it) is refused by. One rule,
/// the one a server holding the same tables applies to the list a client sends: TrinityCore's
/// WorldSession::ValidateAppearance and MeetsChrCustomizationReq, hardened twice (a requirement without a row
/// refuses, and ReqType must have bit 0). An entry is asked, in this order, and the first rule that refuses is its
/// verdict: the model, the option, the option's own requirement, the choice, the choice's requirement; a requirement
/// is asked its row, ReqType, ClassMask, RaceMasks, what is to be earned, and for a choice the choices it needs.
enum
{
    WXL_RULE_ACCEPTED           = 0,
    WXL_RULE_NO_MODEL           = 1,  ///< the race and sex have no ChrModel (ChrRaceXChrModel)
    WXL_RULE_DUPLICATE_OPTION   = 2,  ///< a list only: a later entry names the same option (the last one stands)
    WXL_RULE_NOT_AN_OPTION      = 3,  ///< no such ChrCustomizationOption, or not one of the race and sex's ChrModel
    WXL_RULE_NOT_A_CHOICE       = 4,  ///< no such ChrCustomizationChoice, or not a choice of that option
    WXL_RULE_NO_REQUIREMENT_ROW = 5,  ///< it names a ChrCustomizationReq the set does not hold
    WXL_RULE_NOT_FOR_PLAYERS    = 6,  ///< ReqType without bit 0 (an NPC's choice, a transmogrification's). Guessed.
    WXL_RULE_OTHER_CLASS        = 7,  ///< ClassMask (not 0) without the class's bit, 1 << (class - 1); class 0 has none
    WXL_RULE_OTHER_RACE         = 8,  ///< RaceMasks (64 bits, neither 0 nor -1) without the race's bit
    WXL_RULE_EARNED             = 9,  ///< an achievement, a quest or an item appearance is asked: always refused
    WXL_RULE_NEEDS_CHOICE       = 10  ///< a choice only: the list lacks a choice it needs (ChrCustomizationReqChoice)
};

/// Why an entry or an option is refused, or that it is not.
typedef struct WXL_RuleVerdict
{
    uint32_t rule;           ///< WXL_RULE_*
    uint32_t ofOption;       ///< nonzero: the option itself is refused (rule 3, or 5 to 9 by the option's Requirement)
    uint32_t requirementId;  ///< rules 5 to 10: the ChrCustomizationReq that refuses; 0 otherwise
    uint32_t neededOptionId; ///< rule 10: the option one of whose choices the list lacks; 0 otherwise
} WXL_RuleVerdict;

/// One entry of a player's list (a ChrCustomizationOption and the ChrCustomizationChoice taken for it), and its verdict.
typedef struct WXL_RuledChoice
{
    uint32_t        optionId; ///< in; 0 for the choice's own option (written back when the choice is known)
    uint32_t        choiceId; ///< in
    WXL_RuleVerdict verdict;  ///< out
} WXL_RuledChoice;

/// How near one of the client's appearance bytes is to a look (WXL_LegacyLook::exact).
enum
{
    WXL_LEGACY_NEAREST  = 0, ///< no value of the byte names all the look's choices of its options: the nearest. Guessed.
    WXL_LEGACY_EXACT    = 1, ///< the byte's value names, for each option it stands for, the look's own choice
    WXL_LEGACY_NO_VALUE = 2  ///< the race, sex and class have no value for the byte: left 0
};

/// The client's five appearance bytes for a look (LegacyBytesForChoices).
typedef struct WXL_LegacyLook
{
    uint8_t  bytes[5];       ///< skin, face, hair style, hair colour, facial hair
    uint8_t  exact[5];       ///< WXL_LEGACY_* for each
    uint8_t  padding[2];
    uint32_t namedOptions;   ///< the options the five bytes name through ChrCustomizationConversion
    uint32_t matchedOptions; ///< those of them whose choice named by the bytes is the look's own
} WXL_LegacyLook;

/// Every column of a ChrCustomizationOption row (OptionAt gives four of them).
typedef struct WXL_ChrOptionInfo
{
    uint32_t id;
    uint32_t chrModelId;
    uint32_t categoryId;    ///< ChrCustomizationCategoryID: the ChrCustomizationCategory row the option is listed under
    uint32_t optionType;
    uint32_t orderIndex;
    uint32_t flags;
    uint32_t requirementId; ///< Requirement: a ChrCustomizationReq, 0 for none
    uint32_t secondaryId;
    uint32_t secondaryOrderIndex;
    uint32_t chrCustomizationId;
    uint32_t addedInPatch;
    uint32_t barberShopCostModifier; ///< the bits of a float
} WXL_ChrOptionInfo;

/// Every column of a ChrCustomizationChoice row (ChoiceAt gives five of them).
typedef struct WXL_ChrChoiceInfo
{
    uint32_t id;
    uint32_t optionId;
    uint32_t requirementId;    ///< ChrCustomizationReqID, 0 for none
    uint32_t visRequirementId; ///< ChrCustomizationVisReqID, 0 for none
    uint32_t orderIndex;
    uint32_t uiOrderIndex;
    uint32_t flags;
    uint32_t addedInPatch;
    uint32_t soundKitId;
    uint32_t swatchColor[2];
} WXL_ChrChoiceInfo;

typedef struct WXL_AppearanceApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// A player character from race, sex and ChrCustomizationChoice ids (any order).
    /// @return nonzero when out was filled.
    int(__cdecl* BuildForCharacter)(uint32_t chrRaceId, uint32_t sex,
                                    const uint32_t* choiceIds, uint32_t choiceCount,
                                    WXL_Recipe* out);

    /// A creature or NPC from its CreatureDisplayInfo id: its model, and when the model has geoset data
    /// (CreatureModelData.CreatureGeosetDataID) the geoset of each CreatureDisplayInfoGeosetData row, group
    /// GeosetIndex + 1. @return nonzero when out was filled.
    int(__cdecl* BuildForCreature)(uint32_t creatureDisplayInfoId, WXL_Recipe* out);

    /// The ChrModel a race and sex resolve to; 0 when none.
    uint32_t(__cdecl* ChrModelForRace)(uint32_t chrRaceId, uint32_t sex);

    /// A ChrModel's options, ordered by OrderIndex; index 0-based and dense.
    uint32_t(__cdecl* OptionCount)(uint32_t chrModelId);
    int(__cdecl* OptionAt)(uint32_t chrModelId, uint32_t index, WXL_ChrOption* out);

    /// One option's choices, ordered by OrderIndex; index 0-based and dense.
    uint32_t(__cdecl* ChoiceCount)(uint32_t chrCustomizationOptionId);
    int(__cdecl* ChoiceAt)(uint32_t chrCustomizationOptionId, uint32_t index, WXL_ChrChoice* out);

    /// The texture layout of a ChrModel, known before any choice; 0 when none.
    uint32_t(__cdecl* LayoutForModel)(uint32_t chrModelId);

    /// The sheet size of a layout. @return nonzero when both were filled.
    int(__cdecl* LayoutSize)(uint32_t layoutId, uint32_t* outWidth, uint32_t* outHeight);

    /// The sections tiling a layout, in table order; index 0-based and dense.
    uint32_t(__cdecl* SectionCount)(uint32_t layoutId);
    int(__cdecl* SectionAt)(uint32_t layoutId, uint32_t index, WXL_TextureSection* out);

    /// The UI name of an option ("Hair Style") in the client's locale; "" when it has none, NULL when
    /// the id is unknown. Valid for the process.
    const char*(__cdecl* OptionName)(uint32_t chrCustomizationOptionId);
    /// The UI name of a choice ("Bald"), as OptionName.
    const char*(__cdecl* ChoiceName)(uint32_t chrCustomizationChoiceId);

    /// The ChrModel a CreatureModelData id is drawn as (the model of ChrModel.DisplayID), its race and
    /// sex written; 0 when none.
    uint32_t(__cdecl* ChrModelForCreatureModel)(uint32_t creatureModelDataId, uint32_t* outRace, uint32_t* outSex);

    /// One choice per option of a race and sex's ChrModel, in option order, written to `out` (at most
    /// `capacity`), the count returned (0 when no ChrModel). From, in turn: the client's five appearance bytes
    /// (skin, face, hair style, hair colour, facial hair; null for none) by ChrCustomizationConversion, `extra`
    /// choices, the choice an option keeps for `classId` (0 for none), then each choice held to its requirement
    /// (ChrCustomizationReq class, ReqChoice) and each option left without one given its first allowed choice.
    uint32_t(__cdecl* ResolveChoices)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                                      const uint32_t* extra, uint32_t extraCount, uint32_t* out, uint32_t capacity);

    /// One choice per option of a race and sex's ChrModel for an NPC whose CreatureDisplayInfoExtra row
    /// names its look (CreatureDisplayInfoOption: one row per option, the retail NPC's own), in option order, written
    /// to `out` (at most `capacity`), the count returned; 0 when the row names none or the set lacks the table (the
    /// caller then takes ResolveChoices with the client's bytes). The named choices are kept as they are; an option
    /// they leave out is resolved as ResolveChoices resolves it (`classId`, requirements, first allowed). `outNamed`
    /// (may be null) receives the count of the row's own choices.
    uint32_t(__cdecl* ResolveExtraChoices)(uint32_t creatureDisplayInfoExtraId, uint32_t chrRaceId, uint32_t sex,
                                           uint32_t classId, uint32_t* out, uint32_t capacity, uint32_t* outNamed);

    /// The CreatureDisplayInfo a ChrModel is drawn with (ChrModel.DisplayID: the retail player's display of
    /// its race and sex); 0 when the ChrModel is unknown.
    uint32_t(__cdecl* DisplayForChrModel)(uint32_t chrModelId);

    /// What a character's choices name beside the recipe (BuildForCharacter with the same arguments):
    /// its elements counted by target, its bone sets, its items' geoset changes and its conditional model.
    /// `outSize` is sizeof(WXL_LookExtras) as the caller knows it: no more is written. @return nonzero when out
    /// was filled (the race and sex have a ChrModel).
    int(__cdecl* ExtrasForCharacter)(uint32_t chrRaceId, uint32_t sex, const uint32_t* choiceIds, uint32_t choiceCount,
                                     WXL_LookExtras* out, uint32_t outSize);

    /// The values one of the client's five appearance bytes may take for a new player of a race, sex and
    /// class: `byteIndex` 0 skin, 1 face, 2 hair style, 3 hair colour, 4 facial hair (ChrCustomizationConversion's
    /// OptionID - 1, the order ResolveChoices takes the bytes in). A value is one the conversion names (its Data) whose
    /// choices are open to that player: for each option its rows name, one choice at least of no requirement, or of a
    /// requirement a player meets at creation (ChrCustomizationReq: ReqType bit 0, the class in its ClassMask, no
    /// achievement, quest nor item). Ascending, written to `out` (at most `capacity`), the count of all of them
    /// returned: 0 for a byte the race has no conversion for, a race of no ChrModel, or an index past 4. What a
    /// screen of the client's five appearance buttons needs to cycle a race the client's own CharSections has no
    /// variation for.
    uint32_t(__cdecl* LegacyValues)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t byteIndex,
                                    uint8_t* out, uint32_t capacity);

    /// One choice per option of a race and sex's ChrModel from choices given for one character (a
    /// player's own list, as a server stores it), in option order, written to `out` (at most `capacity`), the count
    /// returned (0 when no ChrModel: every given choice is then WXL_GIVEN_OTHER_MODEL). Each given choice's fate is
    /// written back. A given choice is left out when the set does not hold it, when its option is not one of the
    /// ChrModel's, when the option given with it is not its own, when a later one names the same option, or when it
    /// needs choices the look does not have (ChrCustomizationReqChoice: one required choice at least of each option
    /// the requirement's rows name). A given choice that is kept stands as it is: neither its class, its
    /// requirement's kind, an achievement, a quest nor an item is asked (who may take a choice is not decided here),
    /// and the class's own choice does not replace it. An option without a kept given choice is resolved as
    /// ResolveChoices resolves it: the client's five appearance bytes (null for none), the class's choice, its
    /// requirements, else its first allowed choice. With no given choice the result is ResolveChoices' own.
    uint32_t(__cdecl* ResolveGivenChoices)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                                           WXL_GivenChoice* given, uint32_t givenCount, uint32_t* out, uint32_t capacity);

    // Who may take a choice. The calls below hold no state and read the tables alone: the same answer
    // for the same arguments, from any thread, and no limit of their own on a list's length. `classId` is the
    // character's class (1 to 32); with 0, every requirement that names classes refuses, as the server's does. None
    // of them changes what ResolveChoices, ResolveExtraChoices, ResolveGivenChoices or LegacyValues answer.

    /// Whether an option is open to a character: an option of the race and sex's ChrModel whose own requirement
    /// (ChrCustomizationOption.Requirement) the character meets. The choices a requirement needs are not asked of an
    /// option. @return WXL_RULE_* (0: open); the verdict is written to `out` (may be null).
    uint32_t(__cdecl* RuleForOption)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId,
                                     WXL_RuleVerdict* out);

    /// Whether a choice may stand in a character's list: its option open (RuleForOption), the choice one of that
    /// option (`optionId` 0: its own), its requirement met (ChrCustomizationChoice.ChrCustomizationReqID), and the
    /// choices it needs in `look`: for each option its requirement's ChrCustomizationReqChoice rows name, one of
    /// that option's needed choices among the look's entries. The choice is judged in the place of the look's own
    /// entry of its option, which is not read; the look's other entries are read, not judged. A null `look` asks
    /// nothing of the needed choices: whether the choice is open to the character at all.
    /// @return WXL_RULE_* (0: it may); the verdict is written to `out` (may be null).
    uint32_t(__cdecl* RuleForChoice)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId, uint32_t choiceId,
                                     const WXL_RuledChoice* look, uint32_t lookCount, WXL_RuleVerdict* out);

    /// An option's choices a character may take in a look, by OrderIndex: those RuleForChoice accepts with the same
    /// arguments. Written to `out` (at most `capacity`, may be null), the count of all of them returned: 0 for an
    /// option that is not open, or none of whose choices may stand in that look (earrings the ears do not carry).
    uint32_t(__cdecl* OfferedChoices)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId,
                                      const WXL_RuledChoice* look, uint32_t lookCount, uint32_t* out, uint32_t capacity);

    /// The server's validation of a list, entry by entry: each entry's verdict against the list as it is given (the
    /// choices an entry needs are looked for among all the entries, refused ones too, as the server does). The order
    /// is free; of two entries of one option the earlier is WXL_RULE_DUPLICATE_OPTION. An empty list is accepted.
    /// @return the number of entries refused: 0 when the server accepts the list (once sorted by option).
    uint32_t(__cdecl* JudgeChoices)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, WXL_RuledChoice* list, uint32_t count);

    /// What is left of a list once every entry the server would refuse is taken out, and after them every entry
    /// that needed one taken out, until the server accepts what is left: the largest part of the list it accepts,
    /// the same whatever the order. The entries stay where they are: a kept one has verdict.rule 0, one taken out the
    /// rule that took it out. For a sender that would rather lose an entry than have the whole list refused.
    /// @return the number of entries kept.
    uint32_t(__cdecl* FilterChoices)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, WXL_RuledChoice* list, uint32_t count);

    /// A whole look the server accepts, around the entries given: one choice for every open option that has a choice
    /// to offer, in option order (OrderIndex), written to `out` (at most `capacity`, each verdict.rule 0), the count
    /// returned (0 when no ChrModel). A given entry is kept unless FilterChoices would take it out of the look; its
    /// verdict is written back (`given` may be null: none). An option no kept entry stands for takes the choice the
    /// client's five appearance bytes name for it (ChrCustomizationConversion; `legacyBytes` null for none) when
    /// that choice may stand, else its first offered choice (OfferedChoices in the look so far), and is left out
    /// when it has none. The list a creation panel shows and sends: with no entry and no bytes, a new character's
    /// first look; after a click, the look with the clicked entry in the place of its option's, the choices that
    /// needed the one replaced put back to their option's first offered.
    uint32_t(__cdecl* CompleteChoices)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes,
                                       WXL_RuledChoice* given, uint32_t givenCount, WXL_RuledChoice* out, uint32_t capacity);

    /// The client's five appearance bytes nearest to a look (ChrCustomizationConversion read backwards), for
    /// CMSG_CHAR_CREATE and for whoever draws the character from its bytes alone. Each byte takes, among the values
    /// LegacyValues gives the race, sex and class (among all the conversion's when it gives none), the value whose
    /// rows name the most of the look's choices; then (guessed) for the options left unmatched the nearest swatch
    /// colour (red, green and blue apart, squared) where both choices have one, then the nearest OrderIndex, then
    /// the lowest value. A byte another depends on is taken first (a face by its skin). `outSize` is
    /// sizeof(WXL_LegacyLook) as the caller knows it. @return nonzero when `out` was filled (the race and sex have a
    /// ChrModel and the set holds the conversion).
    int(__cdecl* LegacyBytesForChoices)(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint32_t* choiceIds,
                                        uint32_t choiceCount, WXL_LegacyLook* out, uint32_t outSize);

    /// Every column of an option or of a choice row; `outSize` is the caller's sizeof. @return nonzero when the row
    /// is in the set.
    int(__cdecl* OptionInfo)(uint32_t chrCustomizationOptionId, WXL_ChrOptionInfo* out, uint32_t outSize);
    int(__cdecl* ChoiceInfo)(uint32_t chrCustomizationChoiceId, WXL_ChrChoiceInfo* out, uint32_t outSize);
} WXL_AppearanceApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_APPEARANCE_API_H
