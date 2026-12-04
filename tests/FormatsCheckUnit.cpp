// SPDX-License-Identifier: GPL-3.0-or-later
// A second translation unit of wxl-formats-check.exe: Accounts.hpp is included here too, so that the check can tell
// that the accounts of both units are in one registry.

#include "wxl/mem/Accounts.hpp"

namespace
{
    wxl::mem::Account g_other("test.other");
}

int AccountsSeenByTheOtherUnit()
{
    int accounts = 0;
    wxl::mem::Account::Visit([&](const wxl::mem::Account& a) { accounts += a.Kind()[0] == 't'; });
    return accounts;
}
