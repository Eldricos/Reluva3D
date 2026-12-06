# SimCoaster: money

> **Status:** partial · **Code:** `src/engines/tpw/park/finance.cpp`, `src/engines/tpw/ui/park_windows.cpp` · **Checked against:** the general settings, the string tables · **Confidence:** guessed unless marked

## Overview

The park's money comes in at the gates and from its attractions, and goes
out on building, running costs, wages and research. The Finance menu
(`UITEXT` 841) opens Financial Statistics, Loans and the Share Portfolio
(842 to 844); the Attractions menu's Attraction Finance Controls (836)
sets prices by kind. The finance director writes about the money in the
park's messages (`TAG_SYSTEM.str`): when it runs low or out, when it's
time to repay a loan, and each year's annual report, which moves the
company's share price. Six months in the red and the park is closed
down. The recording opens none of these windows; the settings
(`levels/Standard.sam`, "Money things" and "Shares Game stuff") and the
strings give the rest.

## How it works

### The accounts

Every sum in or out is booked to a line of the accounts, the lines
Financial Statistics shows (`UITEXT` 389 to 398):

| Line | What's booked |
|---|---|
| Gate takings | entry fees |
| Ride, shop, sideshow, facility takings | fares, by the attraction's kind |
| New attractions costs | attractions bought, upgrades, path and queue laid; less what's sold for scrap |
| Attraction running costs | each month's `RunningCost`, and the cost of goods sold |
| Staff wages | each month's |
| Research, loan repayments | counted in the total expenditure, without lines of their own |

The window shows the bank balance, the park's value (its attractions'
scrap values *(guessed)*), this year's income and expenditure by line,
the year rather than the month or all time *(guessed)*, and last month
in summary: its takings, less its expenditure, and the balance (399 to
402). Money is shown "-$ 500" when it's below nothing, as "Cash  -$ {39}"
(967) has it.

### The month's charges

The running costs and wages come off the money at once, as the date
turns to a month's first *(confirmed)*: in the second recording's kept
park, § 14,228 on 30 November 2002 and § 7,232 on 1 December, § 16,331
on 31 December and § 9,688 on 1 January 2003 (`ch013` 56:58 to 57:00,
59:18 to 59:20), while the takings come in a few hundred a day; in its
new park, § 19,659 on 29 February 2000 and § 18,690 on 1 March (35:55,
35:57). On 1 February 2000, with nothing open and no staff, nothing
came off (23:49, 23:50). What each charge holds isn't seen: the park's
staff and its attractions' costs aren't shown together.

An attraction's "Monthly running cost" is its `Upgrades[0].RunningCost`
whatever its level *(inferred)*: the Steamer and Ocean Motion, both
"Upgraded to level 3", show § 50 and § 60, their first levels' costs and
not their third's, § 20 and § 30 (`ch013` 0:30, 0:37, the rides
known by their pictures). Reluva charges that, assuming what's charged
is what's shown *(guessed)*.

### Loans

`LoanInfo[0]` to `[7]` are on offer: an amount, `APRInPercent`,
`RepaymentPeriodInMonths`, and the lender's name in `LOANNAMES.str` by
`Lendername` (a world's own settings name other lenders: Land of
Invention's offers Loans To Your Door, PoshDosh Lending, Cash In A
Dash and Millstone Finance). Each is taken once at a time, after "Are
you sure you want to take out a loan of ${18}" (421). It's repaid in
equal monthly sums: its amount grown by its APR over half its term,
over its months, rounded down, so § 100,000 at 20 percent over 36
months is 100,000 × 1.2^1.5 ÷ 36, § 3,651 a month *(confirmed)*: all
eight loans of the prebuilt park's save have just these
([tpws.md](../formats/tpws.md#the-bank)). Reluva has what's owed start
at all it'll cost and a repayment made each month's first day, the
last month what's left; a loan paid off at once (417), if the money's
there (419), costs all that's still owed *(guessed)*.

The Loans window, as the second recording's (`ch011` 6:20, `ch013`
3:04; measured at 640 × 480) *(confirmed)*: titled "Available Loans" or
"Outstanding Loans" (403, 404) by the tab shown, "Available" or
"Outstanding" (406, 405), both small tabs at (120, 106) and (214, 106);
help and close buttons; on a panel at (99, 134), six column headers
from (119, 150), the available loans' Lender Name, Amount, Loan Term
(months), Interest Rate, Monthly Repayment, Total Payable (407, 409,
408, 410, 411, 412), the outstanding ones' Lender Name, Original
Amount, Months Remaining, Interest Rate, Monthly Repayment, Remaining
Balance (407, 413, 414, 410, 411, 415). A header too narrow for its
label puts it on two lines. Below, a black list at (114, 189), a row
every 10 pixels: the lender from the left, the term and rate ("23%")
in their columns' middles, the sums to the right; the outstanding
loans in red. The first row is chosen when the window opens
*(inferred)*. There's no button to take a loan: the tick asks "TAKE
LOAN / Are you sure you want to take out a loan of §18000" in the
game's dialog box, and its tick takes it, adds the money and closes the
window (`ch011` 6:20 to 6:24) *(confirmed)*. On the Outstanding tab the
tick asks "REPAY LOAN" (416, 417), or says it can't be (418, 419),
likewise *(guessed)*.

### Shares

The company has issued `ShareInfo.CompanySharesIssued` (30,000)
shares, the player owns `InitialSharesOwned` (1,000), at
`InitialSharePrice` (§ 100): a 3 percent stockholding, as the Personnel
File shows in the recording *(confirmed)*. The Share Portfolio shows the
price, the shares owned, their value and the stake (466 to 470), its
title "Portfolio details for {0}, {12}", the player's name and rank
*(guessed)*. Reluva keeps the price in the player's file, so a park's
changes to it last.

Each 1 January the annual report (`TAG_SYSTEM` 262) comes from Mr Banks,
the Finance Director (177, 178), to All Managers (188), signed with his
name and title, as the second recording's of 1 January 2002 (`ch012`
21:32) *(confirmed)*. It gives the year just ended's revenue, profit,
park value, number of visitors and average visitor satisfaction (274 to
279), each on its own line after a blank one. Its opening and its end
depend on the year:

- **The first year:** it opens "Here is the annual report ..." (263),
  the figures have no changes, and it ends that this is the first year
  of reporting (280); the share price doesn't move *(inferred)*.
- **Later years:** each figure has its change from the year before (271
  to 273), cut to a whole percent: the recording's revenue §101,940 is
  "+53%" (53.7), its park value "+123%" (123.7), its visitors "+88%"
  (88.5) *(confirmed)*. Satisfaction's change is in points: 70% against
  44% is "+26%" *(confirmed)*. A loss's change is against the size of
  last year's: −§4,477 after a bigger loss is "+87%" *(confirmed)*. It
  opens with the share price's news instead, one of seven (264 to 270),
  from "what an incredible year" to "dropped like a stone", and ends
  with a word on the year by revenue's and profit's changes (281 to
  289).

`AnnRptSimilarPercentage` (3: "Maximum percentage considered by the
financial director as similar") and `AnnRptBigChangePercentage` (45:
"Minimum percentage considered ... as a major change") divide them. The
news goes by profit's change: the recording's +87% is the best, "what
an incredible year" *(confirmed)*; Reluva takes past the similar
percentage as the third either way, past halfway to the big change the
second *(guessed)*. Its price moved 3% (`{10}`), which fits the profit's
change in money as a share of what the company's worth (its bank
balance, less what it owes, and its park's value, not taken below
§ 10,000), cut to a whole percent *(inferred)*; Reluva moves it so, up
to the big change either way and at least 1% the news's way, and not
within the similar percentage *(guessed)*. The last word: revenue within
the similar percentage, by profit's (281 to 285, both the same, profit
up, well up, down, well down); revenue up and profit down (286), revenue
down and profit up (287), both up (288, the recording's), both down
(289) *(inferred)*; revenue up or down with profit about the same is
taken as both up or both down *(guessed)*. Challenges move the price
too, won or failed ([challenges.md](challenges.md)).

### Running out

`TAG_SYSTEM`'s messages, as Reluva shows them:

- the balance below § 5,000 *(guessed)*: "Your bank balance isn't
  looking very healthy!" (106), under "Cash Problem" (227);
- below nothing: "You have run out of money! If you stay in the red for
  six months you'll go bankrupt." (34; afterwards 35);
- three and five months' firsts in the red (36, 37), under "Urgent Cash
  Problem" (228);
- the sixth, and the park is bankrupt: "you've been in the red for six
  months and the banks are forcing us to close down" (166, "Game Over -
  You Lose!", 165). The park ends when it's put away.
- the money's there to pay off the loans: "why not repay some of the
  money you've borrowed?" (33, "Loan Repayment", 226).

A month counts in the red if it starts in the red *(guessed)*.

### Prices by kind

Attraction Finance Controls (179) sets one kind's prices at once, as the
staff's finance controls do the wages: the kind (Ride Entry Price, Shop
Sale Price, Sideshow Game Price, Bathroom Entry Price, Photo Sale Price,
Park Entry Price, 184 to 189), and the adjustment (180: set to an amount,
change by so much, by a percentage, 181 to 183). Photo Sale Price is the
photo kiosks' ([building.md](building.md#its-window-and-menu)); Shop Sale
Price leaves them out.

## In Reluva

`Park` (`src/engines/tpw/park/finance.cpp`) books the money
(`Park::thisYear`, `lastMonth`), keeps the loans (`availableLoans`,
`takeLoan`, `repayLoan`) and shares, writes the director's messages
(`Park::takeMessages`) and goes bankrupt. `FinanceStatsWindow`,
`LoansWindow`, `PortfolioWindow`, `AttractionFinanceWindow` and
`MessageWindow` (`src/engines/tpw/ui/park_windows.cpp`) are its windows,
Loans as the second recording's and the others laid out by guess in
the style of those the recording shows; the
messages arrive in the Message Center ([park-windows.md](park-windows.md#the-message-center)). `reluva-tool tpw window-shot <game folder> <world folder>
<out.png> <stats|loans|owing|portfolio|prices|report>` draws them; `report`
runs the park to its first annual report. The unit tests
(`tpw.unit.park`, `tpw.unit.ui`) take, repay and pay off a loan, set
prices, run a park into the red to bankruptcy, and read two years'
reports, the first's note and the second's changes.

## Sources and checks

- **Where the facts come from:** the general settings and their
  comments; `UITEXT.str`, `TAG_SYSTEM.str`, `LOANNAMES.str`,
  `CHALLENGE_GENERIC.str`, `MISSION_DESC.str` ("Profit = Bank Balance
  less Outstanding Loans"); the recording's Personnel File at 1:06.
- **How it was checked:** the loans' repayments worked out by hand;
  `window-shot loans` and `owing` beside `ch011` 6:20 and `ch013` 3:04,
  their pieces within a few pixels; the other windows looked over in
  `window-shot`'s pictures; the annual report
  against the second recording's (`ch012` 21:32); the month's charges
  in the HUD's money and date through `ch013`, read a second or two
  apart about each month's turn.

## Open questions

- The other windows' looks; which period Financial Statistics shows;
  what the park's value counts.
- How loans are repaid and charged; whether any can be refused.
- What a month's charge holds: the wages, the running costs, anything
  else; whether an attraction closed or building still costs its
  running cost.
- How exactly the annual report moves the share price and picks its
  news, and what its satisfaction is.
- When the director warns of a low balance; how a month in the red is
  counted.
- Golden tickets, and how the player's shares change.
