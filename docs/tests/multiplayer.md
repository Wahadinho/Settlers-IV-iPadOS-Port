# Multiplayer

## Two copies on one Mac (2026-12-13)

| | |
|---|---|
| Computer | Apple M4, 24 GB, macOS 27.2.1 |
| Build | `make tcc` at 8011b99 with the sync log, headless, `--set skip_intro=1` |
| Network | `--lan-test 1` (host) and `--lan-test 2` (client) on 127.0.0.1 |
| Game | 4 Isles, two players, no AI, found with Search host, both ready, started by the host |
| Clicks | the LAN rows of [development.md](../development.md#click-chains) |

| Result | |
|---|---|
| Game running | from about 70 s; the host logged 1143 ticks, the client 1137 before they were closed |
| Sync checks | each copy sent 4 random checks (msg 4003) and 4 update checks (msg 4006); no desync |
| `tools/synccmp.py` | the same in all 1137 ticks both logs have: tick, seed, count, CRC and every trace line |
| Log size | about 100 lines a tick (118 398 lines for the host) |

Not covered: two computers, Windows and Linux, an AI player, a game of an
hour.
