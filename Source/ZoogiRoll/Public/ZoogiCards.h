// v3.0.0 Card-Driven Rolling Combat, Phase 2: card data, deck rules and the backend adapter (no physics here).
//
// Data: Content/Data/Cards.csv (15 universal cards, stable FName ids) and Content/Data/Decks.csv; the built-in table
// below mirrors the CSV so a missing / broken file never changes rules silently (logged as CARDS data=builtin).
// Rules (FZoogiCardRules) are plain C++ (no UObject / world) so automation tests can drive them directly.
//   * validate before spend: Select / Deselect / Clear never spend; Commit re-validates everything, then spends once.
//   * apply once: Commit is idempotent per player turn (a second Commit returns AlreadyCommitted, spends nothing).
//   * Standby refresh: Card Energy is SET to EnergyPerTurn (not added), the hand is drawn up to HandSize.
//   * turn end: hand + committed cards go to the discard pile; an empty draw pile reshuffles the discard (seeded).
// Toolkit adapter: IZoogiCardBackend is the only seam a deck-building plugin would replace (definitions + shuffle).
// The Roguelike Deckbuilder Toolkit is NOT installed (Phase 1); FZoogiNativeCardBackend is the game's own backend.
// Tuning marked PROPOSED (deck 12 / max 2 copies / defaults) is Evan's Oct 13 call, configurable in [ZoogiRoll.Cards].
#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

enum class EZoogiCardType : uint8 { Infusion, Technique, Defense, Utility, Impact, Terrain, Control };

/** Oct 14 (Evan Q4): element tag stored in card data. Power cards take their power's element; generic cards are Neutral.
 *  Progression (mastery XP) reads it; it never changes card rules or physics. */
enum class EZoogiCardElement : uint8 { Neutral, Void, Fire, Shock, Frost };

/** Expiry tokens from the card book (Phase 3/4 consume them; Phase 2 only stores them). */
enum class EZoogiCardExpiry : uint8
{
	TurnEnd, LeadActionEnd, NextQualifyingEnemyImpact, UntilLocallyClearedOrMatchReset, PersistentTerrainState,
	FirstQualifiedContactOrLeadActionEnd, CommitPreparationThenLeadAction
};

/** What a card needs to be legal at Standby (validated before any spend). */
enum class EZoogiCardTarget : uint8
{
	ActingZoogi,       // Storm, Heavy Roll, Ember, Titan, Precision, Double Impact, Anchor Guard, Recovery Roll
	DefendingZoogi,    // Guard (the acting Zoogi defends itself after its roll)
	BankSurface,       // Bank Strike: a legal static bank surface (arena walls / bumpers)
	NeutralOrb,        // Orb Relay, Orb Magnet: a neutral Arena Orb in play (never an Awaken / power orb)
	EnemyContact,      // Momentum Steal: needs at least one opponent in play
	SurfaceLane,       // Frost
	CrystalPiece       // Crystal Collapse: an intact breakable arena piece (pillars / indestructible excluded). Exempt from the
	                   // global [ZoogiRoll.Arena] bDestruction=False for this card only (Evan, Oct 13 7:58 PM).
};

struct ZOOGIROLL_API FZoogiCardDef
{
	FName Id;                    // stable id, e.g. "storm" (never renamed; saves / ledgers key on it)
	FString Name;                // display, e.g. "STORM"
	int32 Cost = 1;              // Card Energy
	EZoogiCardType Type = EZoogiCardType::Control;
	EZoogiCardTarget Target = EZoogiCardTarget::ActingZoogi;
	EZoogiCardExpiry Expiry = EZoogiCardExpiry::LeadActionEnd;
	float ParamA = 0.f;          // primary tuning (e.g. Heavy Roll force x1.25), Phase 3+ reads it
	float ParamB = 0.f;          // secondary tuning
	int32 CPUWeight = 1;         // CPU Standby preference (higher first)
	FString Rule;                // one-line rule text (card book)
	bool bRequiresAlive = true;  // a KO actor cannot activate (Recovery Roll: explicit in the card book)
	FName RequiredPower;         // Oct 14 (Evan): optional power id gating deck entry (power unlocks); None = always eligible. Empty for all 15 cards.
	EZoogiCardElement Element = EZoogiCardElement::Neutral; // Oct 14 (Evan Q4): Cards.csv column 'element'; data only (progression)
};

/** One physical card in a deck (two copies of Storm are two instances). */
struct FZoogiCardInstance
{
	int32 InstanceId = -1;
	FName CardId;
	bool operator==(const FZoogiCardInstance& O) const { return InstanceId == O.InstanceId; }
};

enum class EZoogiCardResult : uint8
{
	Ok, NotInStandby, UnknownPlayer, UnknownInstance, UnknownCard, AlreadySelected, NotSelected, DuplicateCardType,
	Unaffordable, InvalidTarget, ActorKnockedOut, AlreadyCommitted
};
ZOOGIROLL_API const TCHAR* ZoogiCardResultName(EZoogiCardResult R);

/** Live facts used for target validation at Standby (filled by the game; tests fill it by hand). */
struct FZoogiCardContext
{
	bool bActorKnockedOut = false;
	bool bHasNeutralOrb = true;
	bool bHasEnemy = true;
	bool bHasBankSurface = true;
	bool bHasSurfaceLane = true;
	bool bHasCrystalPiece = false;
};

struct FZoogiCardEvent
{
	int64 EventId = 0;       // unique, monotonically increasing per match (replay-safe accounting)
	int32 Turn = 0;
	int32 Player = -1;
	FName Kind;              // standby / draw / reshuffle / commit / commit_card / discard / reject
	FName CardId;
	int32 InstanceId = -1;
	int32 Cost = 0;
	int32 EnergyAfter = 0;
	int64 CommitId = 0;
	FString Detail;
};

struct FZoogiCardCommitted
{
	FZoogiCardInstance Card;
	int64 CommitId = 0;
	int64 EffectId = 0;      // unique per committed card (Phase 3 effects key on it: apply once)
	bool bKept = false;      // b76 (Evan: "don't remove a skill after use from the list"): the card stayed in the hand
};

struct FZoogiCardPlayerState
{
	TArray<FZoogiCardInstance> DrawPile;    // top = last element
	TArray<FZoogiCardInstance> Hand;
	TArray<FZoogiCardInstance> Discard;
	TArray<int32> Selected;                  // instance ids, in selection order (not spent)
	TArray<FZoogiCardCommitted> Committed;  // spent this turn
	int32 Energy = 0;
	int32 Turn = -1;                         // turn of the open / last Standby
	bool bStandbyOpen = false;
	bool bCommitted = false;
	int32 HandBeforeDraw = 0;                // diagnostics for the per-turn draw (not serialized)
	int32 StandbyN = 0;                      // b288: this player's turns so far this match (SP growth)
	int32 LastDrawWant = 0;
	int32 LastDrawn = 0;
};

/** Toolkit seam: card definitions + shuffling. Swap in a plugin-backed implementation later; rules stay the same. */
class ZOOGIROLL_API IZoogiCardBackend
{
public:
	virtual ~IZoogiCardBackend() = default;
	virtual FName BackendName() const = 0;
	virtual const FZoogiCardDef* FindDef(FName Id) const = 0;
	virtual const TArray<FZoogiCardDef>& AllDefs() const = 0;
	/** Deterministic for a given stream state (replay-safe). */
	virtual void Shuffle(TArray<FZoogiCardInstance>& Cards, FRandomStream& Rng) const = 0;
};

class ZOOGIROLL_API FZoogiNativeCardBackend : public IZoogiCardBackend
{
public:
	explicit FZoogiNativeCardBackend(TArray<FZoogiCardDef> InDefs) : Defs(MoveTemp(InDefs)) {}
	virtual FName BackendName() const override { return TEXT("native"); }
	virtual const FZoogiCardDef* FindDef(FName Id) const override;
	virtual const TArray<FZoogiCardDef>& AllDefs() const override { return Defs; }
	virtual void Shuffle(TArray<FZoogiCardInstance>& Cards, FRandomStream& Rng) const override;
private:
	TArray<FZoogiCardDef> Defs;
};

/** The Roguelike Deckbuilder Toolkit backend (Fab sample project, Blueprint-only, UE 5.6; content migrated to /Game/RLDB).
 *  Card definitions come from /Game/Cards/DT_ZoogiCards, a DataTable on the toolkit's row struct
 *  /Game/RLDB/Blueprints/Structs/FCard (built by Scripts/make_toolkit_cards.py): CardName, Description and the
 *  BP_UseRule_StatCost Cost (paid in the toolkit's Mana stat = our Card Energy) are read by reflection. Gameplay fields the
 *  toolkit has no slot for (target, expiry, physics params, CPU weight) come from the native table by the same row id.
 *  Shuffling stays on our seeded stream: the toolkit's BP_PileComponent shuffle is not seedable (replay safety). */
class ZOOGIROLL_API FZoogiToolkitCardBackend : public IZoogiCardBackend
{
public:
	static constexpr const TCHAR* TablePath = TEXT("/Game/Cards/DT_ZoogiCards.DT_ZoogiCards");
	static constexpr const TCHAR* RowStructPath = TEXT("/Game/RLDB/Blueprints/Structs/FCard.FCard");
	/** Returns null (OutWhy says why) unless the table loads, uses FCard and covers every native id with a readable cost. */
	static TSharedPtr<FZoogiToolkitCardBackend> TryLoad(const TArray<FZoogiCardDef>& NativeDefs, FString& OutWhy);
	virtual FName BackendName() const override { return TEXT("rldb_toolkit"); }
	virtual const FZoogiCardDef* FindDef(FName Id) const override;
	virtual const TArray<FZoogiCardDef>& AllDefs() const override { return Defs; }
	virtual void Shuffle(TArray<FZoogiCardInstance>& Cards, FRandomStream& Rng) const override;
private:
	TArray<FZoogiCardDef> Defs;
};

struct FZoogiCardTune
{
	bool bCards = false;        // [ZoogiRoll.Cards] bCards (default False) / -ZoogiCards / -ZoogiCards=Off
	int32 HandSize = 5;         // card book: "Draw five" (opening hand only; Evan Oct 14: no refill to full each turn)
	int32 DrawPerTurn = 1;      // [ZoogiRoll.Cards] DrawPerTurn: cards drawn at every later Standby
	int32 HandCap = 7;          // [ZoogiRoll.Cards] HandCap: per-turn draws stop at this many cards in hand
	int32 EnergyPerTurn = 5;    // card book: "refresh five Energy"
	int32 EnergyStart = 3;      // b288 (Evan: "SP starts low and grows each turn"): turn 1 = 3 SP, +EnergyGrow a turn, up to EnergyPerTurn (-ZoogiFullSP = old)
	int32 EnergyGrow = 2;
	int32 DeckSize = 15;        // Evan, Oct 14: at least 15 cards
	int32 MaxCopies = 2;        // PROPOSED (Evan, Oct 13)
	int32 MaxCardsPerCommit = 5;
	FString DefaultDeck;        // deck id in Decks.csv
	FString Backend = TEXT("toolkit"); // toolkit (RLDB DataTable, falls back to native) | native
	void Load();                // ini + command line
};

namespace ZoogiCards
{
	/** The 15 universal cards (card book p.17-31). Costs / types / expiries VERIFIED-DOC; Param values PROPOSED (book says so). */
	ZOOGIROLL_API TArray<FZoogiCardDef> BuiltInDefs();
	/** Default 15-card deck (PROPOSED): every card once except Storm / Guard / Precision twice... see Decks.csv. */
	ZOOGIROLL_API TArray<FName> BuiltInDeck();
	/** Parses Cards.csv text (header row required). Returns false (and leaves Out empty) on any malformed row. */
	ZOOGIROLL_API bool ParseCardsCsv(const FString& Text, TArray<FZoogiCardDef>& Out, FString& OutError);
	/** Parses Decks.csv text: deck_id,card_id rows (one row per copy). */
	ZOOGIROLL_API bool ParseDecksCsv(const FString& Text, TMap<FString, TArray<FName>>& Out, FString& OutError);
	/** Deck legality: exact DeckSize, <= MaxCopies per id, known ids. */
	ZOOGIROLL_API bool ValidateDeck(const TArray<FName>& Deck, const IZoogiCardBackend& Backend, int32 DeckSize, int32 MaxCopies, FString& OutError);
	/** Oct 14: tops a short deck up to DeckSize with owned cards (unlock query; null = all owned), <= MaxCopies each, card table order. */
	ZOOGIROLL_API void RefillDeck(TArray<FName>& Deck, const IZoogiCardBackend& Backend, int32 DeckSize, int32 MaxCopies, const TFunction<bool(FName)>& IsUnlocked, TArray<FName>& OutAdded);
	/** Power-unlock seam (Oct 14, Evan): returns true when a power id is unlocked. Unset (default) = everything unlocked and
	 *  deck building is untouched. A power-unlock system registers it (e.g. the menu branch's UZoogiPowerUnlockSubsystem::IsUnlocked). */
	using FPowerUnlockQuery = TFunction<bool(FName /*PowerId*/)>;
	ZOOGIROLL_API void SetPowerUnlockQuery(FPowerUnlockQuery Query);
	ZOOGIROLL_API const FPowerUnlockQuery& GetPowerUnlockQuery();
	/** Oct 14: the human player's saved deck (menu Deck screen). Not registered (or empty / illegal result) = the default deck. */
	using FSavedDeckQuery = TFunction<TArray<FName>()>;
	ZOOGIROLL_API void SetSavedDeckQuery(FSavedDeckQuery Query);
	/** Fills FZoogiCardDef::RequiredPower from Powers.csv text (power_id,...,card_id). Returns cards linked. Unknown cards are ignored. */
	ZOOGIROLL_API int32 LinkRequiredPowers(TArray<FZoogiCardDef>& Defs, const FString& PowersCsv, FString& OutLog);
	/** Same, reading Content/Data/Progression/Powers.csv. */
	ZOOGIROLL_API int32 LinkRequiredPowersFromData(TArray<FZoogiCardDef>& Defs, FString& OutLog);
	ZOOGIROLL_API const FSavedDeckQuery& GetSavedDeckQuery();
	/** Deck-building hook: cards whose RequiredPower is locked never enter the deck; the deck is refilled to DeckSize with other
	 *  eligible cards (definition order, round-robin, <= MaxCopies each). No query = Deck returned unchanged. Deterministic. */
	ZOOGIROLL_API TArray<FName> FilterDeckByUnlocks(const TArray<FName>& Deck, const IZoogiCardBackend& Backend, int32 DeckSize, int32 MaxCopies, const FPowerUnlockQuery& IsUnlocked, FString& OutLog);
	ZOOGIROLL_API const TCHAR* TypeName(EZoogiCardType T);
	ZOOGIROLL_API const TCHAR* ExpiryName(EZoogiCardExpiry E);
	ZOOGIROLL_API const TCHAR* TargetName(EZoogiCardTarget T);
	ZOOGIROLL_API const TCHAR* ElementName(EZoogiCardElement E);
	ZOOGIROLL_API bool ParseElement(const FString& S, EZoogiCardElement& Out);
	/** Force labels in cards mode: CONTROL / DRIVE / LAUNCH = the existing SOFT / MED / FULL power steps (PROPOSED mapping). */
	ZOOGIROLL_API const TCHAR* ForceLabel(int32 PowerStep, bool bCardsMode);
	/** Oct 22 (Evan): the tap-to-play phase gate. Open while the human's own turn is aiming (pre-launch) or rolling /
	 *  airborne after launch; closed during the at-rest settle wait, after the turn ended and on the opponent's turn. */
	ZOOGIROLL_API bool CanPlayInPhase(bool bHumanTurn, bool bStandbyOpenThisTurn, bool bPreLaunchWindow, bool bRolling, bool bAtRestWait);
	/** Oct 22 (Evan): how a card behaves when played after launch.
	 *  Immediate = a launch-time effect re-applied to the moving Zoogi right away (Storm / Heavy Roll speed, Titan mass,
	 *  Frost lane from here, Orb Magnet acquires now); Live = already works during the roll (contact / tick / settle hooks);
	 *  Blocked = nothing left to act on after launch -> unplayable (greyed out) while rolling. Unknown ids = Blocked. */
	enum class EMidRoll : uint8 { Immediate, Live, Blocked };
	ZOOGIROLL_API EMidRoll MidRollMode(FName CardId);
	/** Mid-roll speed boost: scales the horizontal velocity by Mul (direction kept, vertical untouched), capped at Cap cm/s
	 *  (never slows a fast roll below its current speed). */
	ZOOGIROLL_API FVector MidRollVelocity(const FVector& V, float Mul, float Cap);
	/** Orb Magnet target check: any orb (horizontal distance) within Range of From. */
	ZOOGIROLL_API bool MagnetHasTarget(const FVector& From, const TArray<FVector>& Orbs, float Range);
}

/** All card rules for one match. No UObjects; deterministic for (Seed, decks, call sequence). */
class ZOOGIROLL_API FZoogiCardRules
{
public:
	FZoogiCardRules() = default;
	FZoogiCardRules(const FZoogiCardRules&) = delete;
	FZoogiCardRules& operator=(const FZoogiCardRules&) = delete;

	/** Decks: one per player (invalid decks fall back to Fallback, which must be valid). Returns false if nothing valid. */
	bool Init(TSharedPtr<IZoogiCardBackend> InBackend, const FZoogiCardTune& InTune, int32 Seed, const TArray<TArray<FName>>& Decks, const TArray<FName>& Fallback, FString& OutLog);

	/** Opens Standby for P at Turn: closes any other open turn first (end-of-turn discard), refreshes Energy, draws to HandSize.
	 *  Idempotent for the same (P, Turn). */
	void BeginStandby(int32 P, int32 Turn);
	EZoogiCardResult Select(int32 P, int32 InstanceId, const FZoogiCardContext& Ctx);
	EZoogiCardResult Deselect(int32 P, int32 InstanceId);
	EZoogiCardResult Toggle(int32 P, int32 InstanceId, const FZoogiCardContext& Ctx);
	void ClearSelection(int32 P);
	/** Validates the whole selection again, then spends once. Out = the committed cards. */
	EZoogiCardResult Commit(int32 P, const FZoogiCardContext& Ctx, TArray<FZoogiCardCommitted>* Out = nullptr);
	/** Ends P's turn: hand + committed -> discard, Standby closed. Safe to call twice. */
	void EndTurn(int32 P);
	/** Oct 20 (Evan) tap-to-play: after a one-card commit, the same Standby may commit again (energy permitting). */
	void AllowAnotherCommit(int32 P) { if (Players.IsValidIndex(P) && Players[P].bStandbyOpen) Players[P].bCommitted = false; }
	/** Oct 22 (Evan): undo one committed card whose effect found nothing to act on (Orb Magnet, no orb in range): the card
	 *  goes back to the hand, its energy is refunded, it no longer counts as played this turn. False if not found. */
	bool RefundCommitted(int32 P, int64 EffectId);

	/** Pure check (no state change): would selecting this instance now be legal? */
	EZoogiCardResult CanSelect(int32 P, int32 InstanceId, const FZoogiCardContext& Ctx) const;

	const FZoogiCardPlayerState* Player(int32 P) const { return Players.IsValidIndex(P) ? &Players[P] : nullptr; }
	/** b58 (Evan, edge hang "successfully uses 2 SP"): spend Card Energy outside a card commit. False (nothing spent) if P is short. */
	bool SpendEnergy(int32 P, int32 Amount) { if (!Players.IsValidIndex(P) || Players[P].Energy < Amount) return false; Players[P].Energy -= Amount; if (Spent.IsValidIndex(P)) Spent[P] += Amount; return true; }
	/** b58: off-turn cost (Card Energy is 0 between turns): taken from P's next Standby refresh. */
	void AddEnergyDebt(int32 P, int32 Amount) { if (Players.IsValidIndex(P) && Amount > 0) EnergyDebt.FindOrAdd(P) += Amount; }
	/** b87 (Evan: purple spire orbs "+2 SP"): extra Card Energy - straight in during P's Standby, else on top of P's next refresh. */
	/** b90: duel SP (circle match) - straight into P's Card Energy, usable right now */
	void AddEnergyNow(int32 P, int32 Amount) { if (Players.IsValidIndex(P) && Amount > 0) Players[P].Energy += Amount; }
	void AddEnergyBonus(int32 P, int32 Amount) { if (!Players.IsValidIndex(P) || Amount <= 0) return; if (Players[P].bStandbyOpen) Players[P].Energy += Amount; else EnergyBonus.FindOrAdd(P) += Amount; }
	/** Oct 14 dev flag -ZoogiForceCard: make sure Id is in P's open hand (renames the last drawn instance if missing). */
	bool ForceInHand(int32 P, FName Id) { if (!Players.IsValidIndex(P) || Players[P].Hand.Num() == 0) return false; for (const FZoogiCardInstance& I : Players[P].Hand) if (I.CardId == Id) return false; Players[P].Hand.Last().CardId = Id; return true; }
	int32 NumPlayers() const { return Players.Num(); }
	const TArray<FZoogiCardEvent>& Events() const { return Ledger; }
	const IZoogiCardBackend* Backend() const { return BackendPtr.Get(); }
	const FZoogiCardTune& Tune() const { return TuneV; }
	/** Order-sensitive hash of every player's piles, energy and the ledger (replay / save checks). */
	uint32 StateHash() const;
	/** v3 P6 save / resume: piles, energy, selection, ledger, ids and the shuffle stream (backend + tune are not saved). */
	void Serialize(FArchive& Ar);
	/** Total Card Energy spent by P over the match (tests: "costs applied once"). */
	int32 TotalSpent(int32 P) const { return Spent.IsValidIndex(P) ? Spent[P] : 0; }

private:
	void Draw(int32 P, int32 Count);
	void Log(int32 P, FName Kind, const FZoogiCardInstance* C, int32 Cost, int64 CommitId, const FString& Detail);
	const FZoogiCardInstance* FindInHand(int32 P, int32 InstanceId) const;
	EZoogiCardResult CheckTarget(const FZoogiCardDef& D, const FZoogiCardContext& Ctx) const;

	TSharedPtr<IZoogiCardBackend> BackendPtr;
	FZoogiCardTune TuneV;
	FRandomStream Rng;
	TArray<FZoogiCardPlayerState> Players;
	TArray<FZoogiCardEvent> Ledger;
	TArray<int32> Spent;
	int64 NextEventId = 1;
	int64 NextCommitId = 1;
	int64 NextEffectId = 1;
	TMap<int32, int32> EnergyDebt; // b58 edge hang saves made off-turn
	TMap<int32, int32> EnergyBonus; // b87 purple SP orbs
};
