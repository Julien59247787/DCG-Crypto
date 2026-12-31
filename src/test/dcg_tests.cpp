// Copyright (c) 2026 The DailyCrypto developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or https://www.opensource.org/licenses/mit-license.php.

#include "test/test_pivx.h"

#include "coins.h"
#include "consensus/validation.h"
#include "dcg.h"
#include "script/standard.h"
#include "utilstrencodings.h"

#include <boost/test/unit_test.hpp>

namespace Consensus {
bool CheckTxInputs(const CTransaction& tx, CValidationState& state, const CCoinsViewCache& inputs, int nSpendHeight);
}

BOOST_FIXTURE_TEST_SUITE(dcg_tests, TestingSetup)

// Cles publiques lues sur la chaine DCG, avec leur adresse gelee.
static const std::vector<std::pair<std::string, std::string>> vFrozenKeys = {
    {"DSdEmhxJPaQSM6sSvzZKiZSUvbiEQzB3qb", "03cef45e895dca7976711dd77478bbea2982874a2d9c421cb5e1918f08147de6ff"},
    {"DDgbXcCkasujcoVEoLEkkiX47fwerj1jvy", "03e9468c9a34058c8333e3dd110f234f054c0f837b71a92250764b74c99ee7f82e"},
    {"DNV7Hx2MnyRAHmX76qnrCgh4ZBEkSbcHHS", "03fef0cd097b5d91bf9ff7bba49b13d61b2082eff6d0d756f6083917bf092a06fc"},
    {"DSsbpnLGyTAuTfKaL5YrX9vp7K2AnX2HsA", "02722e776204336322c427309b94270d7071f643081f67e7a4ecaa2e14dfb7bccb"},
    {"DH2ok9KJWw7A23qyEdcmY8gDx85PnNTpb4", "024caad99f45894ff80d559c0584e849328b451ca283281b817bc91be1e2dd5e40"},
};

static CPubKey NewPubKey()
{
    CKey key;
    key.MakeNewKey(true);
    return key.GetPubKey();
}

static std::string SpendResult(const CScript& script, int nHeight)
{
    CCoinsView base;
    CCoinsViewCache view(&base);
    const COutPoint out(uint256S("1"), 0);
    view.AddCoin(out, Coin(CTxOut(2 * COIN, script), 1000, false, false), false);
    CMutableTransaction mtx;
    mtx.vin.emplace_back(out);
    mtx.vout.emplace_back(1 * COIN, GetScriptForDestination(NewPubKey().GetID()));
    CValidationState state;
    return Consensus::CheckTxInputs(CTransaction(mtx), state, view, nHeight) ? "ok" : state.GetRejectReason();
}

BOOST_AUTO_TEST_CASE(frozen_key_every_output_form)
{
    const int h = DCG_REBORN_HEIGHT_MAIN;
    const CPubKey other = NewPubKey(), other2 = NewPubKey();
    for (const auto& p : vFrozenKeys) {
        const CPubKey pk(ParseHex(p.second));
        BOOST_REQUIRE(pk.IsValid());
        BOOST_CHECK_EQUAL(EncodeDestination(pk.GetID()), p.first);
        const std::vector<CScript> vForms = {
            GetScriptForDestination(pk.GetID()),
            GetScriptForRawPubKey(pk),
            GetScriptForDestination(CExchangeKeyID(pk.GetID())),
            GetScriptForStakeDelegation(other.GetID(), pk.GetID()),
            GetScriptForStakeDelegationLOF(other.GetID(), pk.GetID()),
            GetScriptForMultisig(1, {other, pk}),
        };
        for (const CScript& s : vForms) {
            BOOST_CHECK_EQUAL(SpendResult(s, h), "bad-txns-frozen-inputs");
            BOOST_CHECK_EQUAL(SpendResult(s, h - 1), "ok");
        }
        // Une cle gelee qui ne fait que staker les pieces d'un autre ne les bloque pas.
        BOOST_CHECK_EQUAL(SpendResult(GetScriptForStakeDelegation(pk.GetID(), other.GetID()), h), "ok");
    }
    for (const CScript& s : {GetScriptForDestination(other.GetID()), GetScriptForRawPubKey(other), GetScriptForStakeDelegation(other2.GetID(), other.GetID()),
                             GetScriptForMultisig(1, {other, other2}), CScript() << OP_TRUE, CScript()}) {
        BOOST_CHECK_EQUAL(SpendResult(s, h), "ok");
    }
}

BOOST_AUTO_TEST_CASE(project_addresses_not_frozen)
{
    for (const auto& p : DcgRebornReserve()) {
        BOOST_CHECK(!DcgIsFrozenScript(DcgScript(p.first)));
    }
    BOOST_CHECK(DcgIsFrozenScript(DcgScript("DAZaQzuAB5mo9cRtMwjdQdpQ9LHMpfz9UH")));
}

BOOST_AUTO_TEST_SUITE_END()
