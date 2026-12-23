*This project has been created as part of the 42 curriculum by cdaureo-, lvargas-, djareno.*

# ft_irc

## Description

`ft_irc` is an Internet Relay Chat (IRC) server written in C++98. The goal of the project is to implement a real-time communication server that allows multiple clients to connect over TCP, authenticate, join channels, exchange private and channel messages, and manage channel permissions.

The server uses a single event loop based on `poll()` and non-blocking sockets to handle multiple clients without creating a thread or process for each connection. Each client has independent input and output buffers so that fragmented commands and partial writes can be handled without blocking other clients.

The project implements the mandatory IRC features of the 42 subject and uses Irssi as its reference client. It is an educational server, not a complete implementation of every IRC or IRCv3 command. Server-to-server communication and TLS are outside its scope.

## Instructions

### Requirements

- A Unix-like system with POSIX networking support (tested on Linux).
- A C++ compiler compatible with C++98 and the `make` build tool.
- An IRC client such as Irssi, or a TCP client such as Netcat for manual testing.
- Valgrind is optional and can be used to check memory management.

### Compilation

From the root of the repository, run:

```sh
make
```

The Makefile builds the `ircserv` executable using `c++`, `-Wall -Wextra -Werror` and `-std=c++98`. Object files are stored in the `build/` directory.

| Command | Description |
| --- | --- |
| `make` | Build or update the executable. |
| `make clean` | Remove object files. |
| `make fclean` | Remove object files, the build directory and the executable. |
| `make re` | Clean and rebuild the project. |

### Execution

```sh
./ircserv <port> <password>
```

For example:

```sh
./ircserv 6667 prueba
```

- `port`: the TCP port on which the server listens (the implementation expects a port between 1024 and 65535).
- `password`: the password clients must supply to register with the server.

Press `Ctrl+C` in the server terminal to stop it cleanly. The server closes its listening socket and active client connections.

### Connect using Irssi

Open a new terminal and run:

```sh
irssi --noconnect
```

Inside Irssi, connect to the server:

```text
/connect -notls 127.0.0.1 6667 prueba Alice
```

Open another Irssi instance and connect a second user using the nickname `Bob`:

```text
/connect -notls 127.0.0.1 6667 prueba Bob
```

The `-notls` option is necessary because this server uses plain TCP rather than TLS. Irssi handles the IRC registration commands automatically.

### Usage example

From Alice's Irssi session:

```text
/join #demo
```

Alice creates the channel and becomes its first operator. From Bob's session:

```text
/join #demo
/msg Alice Hello Alice!
/msg #demo Hello everyone!
```

As a channel operator, Alice can manage the channel:

```text
/mode #demo +t
/topic #demo Welcome to the demo channel
/mode #demo +o Bob
/mode #demo -o Bob
/kick #demo Bob Please rejoin later
```

Users can leave a channel with `/part #demo` or disconnect from the server with `/quit`.

## Features

### Client registration and communication

- Password authentication using `PASS`.
- Nickname selection, validation, uniqueness and changes using `NICK`.
- Username registration using `USER`, with a welcome reply only after successful registration.
- Minimal `CAP` negotiation for compatibility with Irssi.
- Server keepalive replies using `PING` and `PONG`.
- Private messages between registered users and messages broadcast to channel members.
- IRC-style numeric replies for successful operations and errors.
- Case-insensitive nickname and channel lookup according to IRC case folding.

### Channels and operators

- Creation and management of channels and their member lists.
- Automatic operator status for the first member of a newly created channel.
- Joining and leaving channels, listing members on join, and sharing topics and mode changes.
- Support for invitations, kicking users and granting or removing operator privileges.
- Removal of empty channels and cleanup of memberships and invitations on disconnect.

### Supported commands

| Command | Purpose |
| --- | --- |
| `PASS` | Supply the server password. |
| `NICK` | Set or change a nickname. |
| `USER` | Supply user registration information. |
| `CAP` | Negotiate the minimal capabilities supported by the server. |
| `PING` | Request a `PONG` reply. |
| `PRIVMSG` | Send a message to a nickname or a channel. |
| `JOIN` | Create or enter a channel, optionally providing its key. |
| `PART` | Leave a channel with an optional reason. |
| `KICK` | Remove a member from a channel. |
| `INVITE` | Invite a user to a channel. |
| `TOPIC` | Query or change a channel topic. |
| `MODE` | Query or modify channel modes. |
| `QUIT` | Disconnect with an optional reason. |

### Channel modes

| Mode | Purpose | Example (Irssi) |
| --- | --- | --- |
| `i` | Enable or disable invite-only access. | `/mode #demo +i` |
| `t` | Restrict topic changes to channel operators. | `/mode #demo +t` |
| `k` | Add or remove a channel password. | `/mode #demo +k secret` |
| `o` | Grant or remove channel operator privileges. | `/mode #demo +o Bob` |
| `l` | Set or remove the maximum number of channel members. | `/mode #demo +l 5` |

Operators can modify these modes using `+` and `-`. The server validates mode arguments and supports combined mode changes, such as `/mode #demo +it`.

## Implementation

### Networking and I/O

The listening socket and accepted client sockets are configured in non-blocking mode. A single `poll()` loop monitors the listening and client sockets for incoming data, writable events, and disconnections.

Incoming data is appended to the corresponding client's input buffer. Commands are processed only after a complete `\r\n`-terminated line has arrived. Multiple complete commands received together are processed in order, while incomplete commands remain buffered for the next read. Oversized input lines are rejected by disconnecting the client.

Outgoing IRC replies are added to each client's output buffer. `POLLOUT` is enabled when data is waiting to be sent. If only part of the buffer is sent, the remaining data stays queued for a later writable event. When the buffer becomes empty, `POLLOUT` is disabled.

### Project structure

| File | Responsibility |
| --- | --- |
| [`src/main.cpp`](src/main.cpp) | Argument validation, server startup and signal handling. |
| [`src/server/Server.cpp`](src/server/Server.cpp) | Socket management, event loop, client lifecycle, channel joins and modes. |
| [`src/client/Client.cpp`](src/client/Client.cpp) | Per-client identity, registration state and input/output buffers. |
| [`src/channel/Channel.cpp`](src/channel/Channel.cpp) | Channel state, memberships, operators, invitations, topics and mode settings. |
| [`src/parser/parser.cpp`](src/parser/parser.cpp) | Parsing incoming IRC messages, commands and parameters. |
| [`src/commands/Commands.cpp`](src/commands/Commands.cpp) | Registration, capability negotiation, messaging and channel commands. |
| [`include/irc/`](include/irc/) | Class declarations and parser interfaces. |
| [`Makefile`](Makefile) | Compilation rules and build targets. |

## Testing

During development, the server was tested using real Irssi clients and automated TCP checks. The tested implementation successfully completed 60 automated functional checks covering registration, invalid passwords and nicknames, fragmented commands, private and channel messaging, modes, operator permissions, invitations, disconnections and repeated connections.

A separate test used four simultaneous Irssi clients. A load test also delivered 9,000 messages in order while checking that another client could still communicate with the server. Valgrind detected no memory leaks or memory errors in those test runs, including shutdown with clients still connected.

To reproduce a manual memory check, start the server using:

```sh
valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes ./ircserv 6667 prueba
```

Connect multiple clients, exchange messages, create and manage channels, then stop the server with `Ctrl+C`. Review the heap summary, error summary and open file descriptors. These development tests are not a substitute for the official 42 evaluation.

## Resources

- [RFC 1459 — Internet Relay Chat Protocol](https://www.rfc-editor.org/rfc/rfc1459)
- [RFC 2812 — Internet Relay Chat: Client Protocol](https://www.rfc-editor.org/rfc/rfc2812)
- [IRCv3 Capability Negotiation](https://ircv3.net/specs/extensions/capability-negotiation.html)
- [Irssi documentation](https://irssi.org/documentation/)
- [Linux manual: poll(2)](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Linux manual: socket(2)](https://man7.org/linux/man-pages/man2/socket.2.html)
- [Linux manual: fcntl(2)](https://man7.org/linux/man-pages/man2/fcntl.2.html)
- [Valgrind documentation](https://valgrind.org/docs/manual/manual.html)
- [Project subject](docs/en.subject.pdf)

### Use of AI

AI assistance was used during development to support the registration and command implementation, review the repository layout, and document the project. In particular, it helped explain and review client authentication (`PASS`, `NICK`, `USER` and `CAP`), IRC parsing, numeric replies, messaging, socket handling and channel commands.

AI was also used to prepare and run local TCP tests, verify behaviour with Irssi, analyse memory-management and network edge cases, propose corrections, and revise this English README. The suggestions and test results served as development and review aids; they do not represent an official evaluation result.

Further details about earlier AI-assisted changes to the code are documented in [Changes to existing code](docs/changes-to-existing-code.md).
