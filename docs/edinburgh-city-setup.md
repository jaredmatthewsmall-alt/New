# Edinburgh City: Asian Five setup guide

The game has to create the save. Follow these steps, then open the save in FM Advisor; its
**Club policy** tab checks your squad against the rules in `policies/edinburgh_city.json`.
Menu names may differ slightly in your version of the game.

## 1. Start the career

1. Start a new career and choose the 2025/26 start.
2. Load Scotland down to League Two, or Edinburgh City won't be playable.
3. Add Japan, South Korea, Thailand and Indonesia if your game lists them. View-only is enough.
4. In the advanced or database options, load extra players **based in** those four countries and
   players **of** those nationalities. Without this there may be very few to scout. It slows the game.
5. Pick Edinburgh City and save as `Edinburgh City - Asian Five`.

## 2. Day one

- **Check the league table.** Published 2025-26 results only add up if the club had a 15-point
  deduction. If your game includes it, staying up is the first-season goal.
- **Check the work permit rules.** Look at whether your club can get permits, and ask about a real
  target before planning around him. This is the biggest risk to the plan: players from abroad need a
  Scottish FA endorsement, and young players without international caps can find that hard to get.
  If nobody qualifies, leave the place empty rather than lowering the standard.
- **Check wages.** Compare what a target wants with your best-paid Scottish player.
- Set the formation to 4-2-3-1 with a direct counter-attacking style.
- Make a shortlist for each slot and assign scouts to Japan and South Korea first.

## 3. The five places

| Country | Position | Profile | Age when signed | Maximum |
|---|---|---|---|---|
| Thailand or Indonesia | ST | Channel Forward | 18-23 | 1 |
| Japan | CM first, then LW | Deep-Lying Playmaker; Winger or Inside Forward | 18-22 | 2 |
| South Korea | CB, RB | Centre-Back; Full-Back | 18-23 | 2 |

Attributes to look for:

- **Channel Forward:** pace, acceleration, off the ball, finishing, composure
- **Deep-Lying Playmaker:** passing, first touch, vision, decisions, composure
- **Winger or Inside Forward:** pace, dribbling, technique, crossing or finishing
- **Centre-Back:** marking, tackling, heading, positioning, jumping reach
- **Full-Back:** tackling, positioning, pace, stamina, work rate

## 4. Season targets

| Season | Japan | South Korea | Thailand/Indonesia | Total |
|---|---|---|---|---|
| 1 (2025/26) | 1 | 1 | 0 | 2 |
| 2 (2026/27) | 1 | 1 | 1 | 3 |
| 3 (2027/28) | 2 | 1 | 1 | 4 |
| 4 (2028/29) | 2 | 2 | 1 | 5 |
| 5 onward | 2 | 2 | 1 | 5 |

## 5. Each transfer window

1. Save the game and open it in FM Advisor.
2. On **Club policy**, name any new foreign player's country. You do this once per country.
3. Clear anything marked High before signing anyone.
4. Fill the places listed under Recruit, then look to the academy, then to other Scottish players.

## How the rules are applied

- The senior squad is 23: up to 5 foreign players and at least 18 Scots.
- Anyone whose main nationality isn't Scottish counts as foreign, including English and Irish players
  already at the club. Let them go as contracts end; you don't need to clear them on day one.
- A dual national counts by his main nationality only.
- Players in youth or reserve teams don't count. Loans in do.
- **Players you have loaned out aren't in the squad data**, so count foreign ones yourself.
- Age is checked at signing, so a player is never flagged for getting older.

To change a rule, edit `policies/edinburgh_city.json` in Notepad and restart the program. If you start
in a different season, change `first_season`.
