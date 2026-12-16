# Hosting a match from your own PC

For players who host friends (listen server). For a community server that runs without a player, see [DEDICATED_SERVER.md](DEDICATED_SERVER.md). There is no central server, account or matchmaking: the host's PC is the server.

Status: the steps below match the current source. Play between two real machines, over a LAN or the Internet, has **not** been tested yet ([TWO_PC_TEST.md](TWO_PC_TEST.md)).

## 1. Before you start

- Everyone needs the same version of the game; another version is refused at connection.
- Up to 12 players (6 against 6), including the host.
- A wired connection and a PC that runs the game comfortably make the best host: everyone's match depends on it and on your upload bandwidth.

## 2. Host and invite

1. In the game menu (M), choose "Héberger une partie".
2. Allow the Windows firewall prompt for **private networks**. If no prompt appears and friends cannot connect, check that inbound **UDP 7777** is allowed for the game.
3. Open "Partie privée" and choose "Créer et copier le code". The code is valid for 60 minutes. Send it to your friends by any means you like.
4. "Révoquer" cancels the code, so it cannot be used to join again.

From the first code you create until you stop hosting, the game is private: joining needs a code, your address alone is refused. This stays true once the code has expired or been revoked; create a new one to invite someone else.

Your friends paste the code in "Partie privée" and choose "Rejoindre". If you never created a code, they can also join with your address, and keep it as a favourite server.

## 3. Same network or Internet

**Same home network:** leave the address field empty; the code uses your local address.

**Over the Internet:**

1. In your router, forward **UDP 7777** to your PC's local address (`ipconfig` shows it).
2. Type your **public** address in the address field before creating the code.
3. Remove the forwarding rule when you stop hosting.

If your router's Internet address differs from the address websites see, your provider uses carrier-grade NAT: incoming connections will not arrive. Let another player host, or use a virtual network that all players install (ZeroTier, Radmin VPN). Never open ports other than the game port, and never put your PC in the router's DMZ.

## 4. What others can see

- You see the address of everyone who joins you, and your code contains yours.
- People who join see your address, as do the network operators in between.
- The game is client-server: it does not send one guest's address to another. This has not been checked with a network capture.
- Game logs can contain addresses and the code's secret: remove them before sharing a log.

Share codes only with people you trust.

## 5. Who decides in a match

The host's game decides hits, score and results. Guests cannot be protected against a host who runs a modified game, so join hosts you trust. Results from player-hosted matches are not verified rankings.

## 6. Removing a player

Type in the chat box, as host:

| Command | Effect |
|---|---|
| `/joueurs` | Lists the connected players. |
| `/kick NAME` | Removes the player. They can join again. |
| `/ban NAME` | Removes the player and refuses their network address until you close the game. |
| `/ban NAME 7j` | The same for 7 days (1 to 3650), kept when you restart. `toujours` instead of `7j` sets no end. |
| `/bans` | Lists the bans by name. |
| `/unban NAME` | Lifts that ban. `/unban` alone lifts them all. |
| `/modo NAME` | Lets a connected player use `/kick` until they disconnect. `/demodo NAME` takes it back. |

A ban is by network address: it also refuses others behind the same address, and it does not stop someone who changes address.

## 7. Limits

- The match ends when the host closes the game or loses the connection; there is no host migration.
- There is no list of public matches and no online friend status: invitations are sent by hand.
