# Hosting a match from your own PC

For players who host friends (listen server). For a community server that runs without a player, see [DEDICATED_SERVER.md](DEDICATED_SERVER.md). There is no central server, account or matchmaking: the host's PC is the server.

Status: the steps below match the current source. The owner reported a direct-IP join, and a reconnection after a match restart, between two PCs on the same LAN (Arena, test.9). A private code between two PCs, a full match and play over the Internet have **not** been verified ([TWO_PC_TEST.md](TWO_PC_TEST.md)).

## 1. Before you start

- Everyone needs the same version of the game; another version is refused at connection.
- Up to 12 players (6 against 6), including the host.
- A wired connection and a PC that runs the game comfortably make the best host: everyone's match depends on it and on your upload bandwidth.

## 2. Host and invite

1. In test.9, press M from the arena and choose "Héberger une partie". Newer builds start on the home screen: choose Jouer to access hosting. The menus differ between builds.
2. Allow the Windows firewall prompt for **private networks**. If no prompt appears and friends cannot connect, check that inbound **UDP 7777** is allowed for the game.
3. Wait until the hosted map has loaded: a code cannot be created before. Then open "Partie privée" and choose "Créer et copier le code". The code is valid for 60 minutes. Send it privately to the friends you want to invite.
4. "Révoquer" stops new players from using the code. It does not remove connected players (see section 6), and a player whose running client still holds its previously admitted slot may reconnect while there is room.

From the first code you create until you stop hosting, the game is private: joining needs a code, your address alone is refused. This stays true once the code has expired or been revoked; create a new one to invite someone else.

Your friends paste the code in "Partie privée" and choose "Rejoindre". If you never created a code, they can also join with your address, and keep it as a favourite server.

## 3. Same network or Internet

**Same home network:** use the host PC's local IPv4 address on the active Ethernet or Wi-Fi adapter (`ipconfig` shows it). If the automatically suggested address is wrong (several network adapters, VPN or virtual machine), enter the local IPv4 before creating the code. Do not use localhost or the public address for this test.

**Over the Internet:**

1. With the permission of the router's owner, forward **UDP 7777** to your PC's local address (`ipconfig` shows it).
2. Type your **public** address in the address field before creating the code.
3. Remove the forwarding rule when you stop hosting.

If your router's Internet address differs from the address websites see, there is another router or your provider's carrier-grade NAT in front of it: a rule on your router alone is not enough. Let another player host, or use a separately authorized virtual network as a different case, not as evidence of direct Internet reachability. Never open ports other than the game port, and never put your PC in the router's DMZ.

## 4. What others can see

- You see the address of everyone who joins you, and your code contains yours.
- People who join see your address, as do the network operators in between.
- The game is client-server: it does not send one guest's address to another. This has not been checked with a network capture.
- Game logs can contain addresses and the code's secret: share only short excerpts with these removed, never the whole log.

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
