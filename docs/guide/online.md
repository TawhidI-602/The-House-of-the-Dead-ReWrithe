# Online co-op

Up to four PCs, no server and no account. Back to the [front page](../../README.md).

## Online co-op

Up to four PCs, peer to peer (no server, no account): the main menu's Co-op > **Online Co-op**. The host picks
**Host a Game** -> Start Hosting and gets a short **join code** (`K7QX-M2PD-H4TA-9BCE`: 16 letters / digits, a new one
each time; Copy Code). Friends pick **Join a Game** and type or paste it (Ctrl+V). On the same network the code finds
the host by itself (the game is also in the page's list). The host can press **Play Alone** to start before anyone has
joined; a friend can join a running game, and rejoin it if the line drops (the seat comes back at once). Rollback keeps
the game smooth on ordinary internet pings; F3 shows the ping.

- **Players**: 2 PCs (with 4 players: two on each), or **Up to 4 PCs** with **Your Seats** 1 or 2 on each PC (a
  second person on the same PC plays with the Player 2 input).
- **Game Mode** (Host page): Arcade, **PC Mode** (each player picks a character on their own PC; the host's Continues
  count for everyone) or **Boss Mode** (the host picks the boss or All Bosses). Each PC keeps its own high-score table.
- **Same files**: every PC needs the same version of ReWrithe and the same arcade ROMs; PC Mode / Boss Mode also need
  the same 1998 PC game folder on every PC. A PC whose files differ is told so plainly at the join.

Step by step for players (also in the portable copy as `ONLINE HOWTO.txt`): [docs/online_howto.md](../online_howto.md).
Routers and tests: docs/netplay.md.

Security: everything between the two PCs is encrypted and authenticated (Monocypher, the same on Windows and Linux: a
password-authenticated key exchange, CPace on X25519, then XChaCha20-Poly1305), so a stranger who knows the address can neither join nor read nor
change anything, and an intercepted handshake gives nothing to guess the password with. A host exposes one UDP port
only while hosting (asked of the router by UPnP, removed again) and announces its game on the local network without any
secret; Stop Hosting / leaving the game / closing ReWrithe ends it. Windows Firewall asks once: allow Private networks.
