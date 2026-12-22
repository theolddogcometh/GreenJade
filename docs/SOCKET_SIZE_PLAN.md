# Pickup

Queued for the knano Grok worker. Carry out the order of work below.
One writer file: `kernel/net/net_tcp.c`. Do not bump `GJ_IMAGE_VERSION`.
Do not edit `docs/FLYLOG.md`. Do not flash.

# Socket size for a Linux-app microkernel

GreenJade is a microkernel that hosts Linux drivers and Linux applications. HTTP servers are in that set. SSH is where we start, because a login on the lab NIC is how we debug the machine, not because one OpenSSH session is the product.

The kapteko run (the post from @ats) put 16 million idle HTTP servers in 10 GB by keeping each idle connection near 620 bytes. Linux charged 3384 bytes before any payload. Our TCP slot charges 5648 bytes and the table holds 16 of them. The socket work is to get idle connections into that few-hundred-byte class, and to make an active connection fast, while the Linux `socket` / `poll` / `read` / `write` ABI stays what httpd and sshd already call.

Dual DoD B stays open until a host login. This plan does not bump a stamp.

## What we have, measured

`struct tcp_sock` in `kernel/net/net_tcp.c` is **5648 bytes**. `g_aT` in `build/kernel/net/net_tcp.o` is `0x16100` = 16 × 5648 = **90368 bytes**, always resident. The object is newer than the source (2026-11-14).

| Piece | Bytes | When it is touched |
|---|---:|---|
| `aRx[4096]` | 4096 | Every received payload byte |
| `aRtx[1460]` | 1460 | Last unacked segment (`TCP_MSS` = 1500 − 40) |
| Ports, sequences, flags, peer MAC | 92 | Connect, ACK, poll |
| Global `s_aRxHold[4096]` | 4096 | One parked post-auth receive, not per socket |

A free slot costs the same as a live one. `socket()` is `alloc_slot()` plus fd = 96 + index. There is no `file`, no inode, and no dentry. That part is already ahead of Linux. The buffer glued to every slot, including listen and idle, gives it back.

`push_rx` and `net_tcp_recv` copy **one byte at a time**, with a `% TCP_RX_MAX` per byte, while holding `g_lockT` (one spinlock for the whole table). A 4 KB read is 4096 modulo operations under the same lock poll and retransmit need. One lock is fine for a handful of SSH fds. It is the wrong lock once one process holds a large idle connection table.

The advertised window is `TCP_RX_MAX - u32RxLen`, so it never exceeds **4096**. Retransmit state is **one segment**. There is no SACK and no window scale. Checksums are software on purpose: 8168 checksum offload ate the SSH banner (0.1.420–0.1.422). `TCP_MAX` is 16, so the ABI runs out of sockets before memory does.

The other socket is `struct net_lo_sock`: **552 bytes**, 16 of them, **8832 bytes** (`g_aSocks` is `0x2280`). It is the soft loopback table (512-byte ring). It is not the wire path. There is no kernel UDP PCB. Datagrams are the loopback table or the Ethernet echo path. A Linux HTTP server also opens UDP (DNS) and loopback; those tables get the same split later, after TCP, because TCP is what sshd and httpd block on.

## What the other stacks actually pay

Control-block bookkeeping is the column that decides how many idle connections fit. Payload buffers are extra on every system except ours, where the buffers are inside the struct.

| Stack | Idle / listen cost | Established, empty queues | Where the bytes go | What scales the fast path |
|---|---|---|---|---|
| **GreenJade TCP** | 5648, always | 5648, always | 4096 RX + 1460 RTX inline. No VFS object. | One lock, byte copy, 4 KB window, 16 slots |
| **Linux 6.x** | **3384** measured by the kapteko run | Same 3384 until data arrives | `tcp_sock` 2240 (Feb 2024 pahole was 2304; slab object has been 2368). `socket_alloc` 768 (128-byte `socket` + sockfs inode). `file` 184. `dentry` 192. `sk_buff` is ~240 plus a page, charged only when a segment is queued. Default `tcp_rmem` is ~128 KB and is not preallocated. | Cache-line groups in `tcp_sock`. Per-socket lock. `memcpy` / page fragments. Window scale, SACK, TSO. |
| **FreeBSD** | socket + inpcb + tcpcb, one allocation on current main (`inpcb` embedded in `tcpcb`) | Same, plus mbufs when data is queued | `tcpcb` is laid out on 64-byte lines for `tcp_input` / `tcp_output` (r333041). Two `sockbuf`s point at an mbuf chain (`MSIZE` 256, cluster 2 KB). No published `sizeof(tcpcb)` in this pass; the object is in the same kilobyte class as Linux, with the buffer still separate. | Per-inp lock, mbuf external storage, SACK, rack/bbr as a function block. |
| **illumos / Solaris** | `sonode` + `conn_t` + `tcp_t` | Same, plus an `mblk` chain only while data is queued | `sonode` carries a vnode, an ops vector, a condvar, and proto props. `tcp_t` is the TCB. Sockfs TCP does not put the payload in the TCB. No `sizeof(tcp_t)` was compiled here. | Per-connection squeue, mblk chains. The vnode is the same kind of tax as Linux's inode. |
| **Windows** | `AFD` endpoint + `TCP_LISTENER` or `TCP_ENDPOINT`; a `TCB` once the handshake exists | TCB plus AFD windows | Three objects, named by `tcpip.sys` cleanup strings. A public disassembly shows TCB fields past offset `0x2C6`, so the TCB is at least ~720 bytes and the rest is unpublished. Default receive window starts at 16 KB and autotunes (17520 on Ethernet). It is not a compile-time array inside the TCB. | IOCP, autotuned window, offload. AFD and the TCB are different locks. |
| **lwIP** | `tcp_pcb_listen` from its own pool | `tcp_pcb` plus `pbuf`s only while data exists | `listen()` frees the full PCB and allocates a smaller listen PCB. | Short PCB, buffers on demand. |
| **smoltcp (the article)** | Part of the **620-byte idle server** | ~1 KB for an active server in that run | The 620 is their guest plus the socket. DPDK and `AF_XDP` change how frames enter. They are not why the socket got small. | No kernel socket, inode, or dentry. Fixed sockets, no heap. |

An idle Linux listen socket is 3384 bytes and holds no payload. An idle GreenJade slot is 5648 bytes and holds 5556 bytes of buffer it is not using. Their 620-byte figure includes a tiny purpose-built guest. A real httpd process is larger than that and is shared across every socket the process owns. The kernel's job is to stop being the per-connection tax. At 192 bytes of TCB, one gigabyte holds about five million idle connections. At 5648 bytes it holds about 180 thousand, and today the table stops at 16.

## What "competitive" means

Two costs, kept separate.

**Per idle connection**, listen or established with nothing queued: a TCB of **≤ 192 bytes**, no receive ring, no retransmit buffer. That is the number an HTTP keep-alive table multiplies. It is in the same class as the article's idle server once their guest overhead is set aside, and it is far under Linux's 3384.

**Per active connection**, bytes in flight only. A ring comes from a pool when data arrives or when the peer's window has to be honest, and it goes back when the queue drains. Default cap **32 KB**, which is a gigabit LAN at about 0.25 ms RTT (32 KB / 0.25 ms ≈ 1 Gbit/s) and is enough for sftp on the lab NIC. The session ring stays ≥ 3000 bytes while SSH KEX is in flight. A listen socket never takes one. An idle keep-alive does not keep one.

**Per byte moved:** one `memcpy` of each contiguous span. The lock covers ring indexes. The copy into the caller buffer happens after the lock drops. Checksums stay in software until the operator names an 8168 offload retry. The banner bug (0.1.420–0.1.422) is why.

**The table** is an array of the small TCB, sized for many fds, not for sshd's handful. The ring pool is sized for concurrent *active* transfers. Those two knobs move independently. SSH debug needs a few of each. An HTTP server needs a large TCB table and a much smaller ring pool.

A process still costs an address space and a thread. This plan does not promise 16 million httpd processes. It promises that the socket is not why a server runs out of memory or out of fds first.

## Shape

```c
struct tcp_tcb {
    /* line 0: input and output touch these together */
    u32 snd_una, snd_nxt, rcv_nxt;
    u16 lport, rport;
    u16 peer_wnd;
    u8  state, flags;          /* listen, fin, rst, shut */
    u8  ring;                  /* 0 = none; else pool index + 1 */
    i16 peer;
    /* line 1: cold for an idle keep-alive */
    u8  rip[4], rmac[6];
    u32 rtx_seq, rtx_len, rtx_tick;
    u8  rtx_flags;
};

struct tcp_ring {
    u32 head, len;
    u16 cap;                   /* <= 32 KiB */
    u8  rx[/* cap */];
    u8  rtx[TCP_MSS];          /* 1460 while one segment is unacked */
};
```

`listen` and idle established hold a `tcp_tcb` only. `accept` that is about to carry data, and any queue that becomes non-empty, takes a ring. `TIME_WAIT` drops the ring and keeps the small TCB for the short timer. The fd stays `96 + slot` for the current ABI. Growing past 16 is a bigger TCB array, not a bigger struct.

`push_rx` becomes two `memcpy`s (tail to end, then wrap). `net_tcp_recv` records `head` and `len`, drops `g_lockT`, then copies into the caller. `s_aRxHold` folds into the session ring that already holds the post-auth bytes.

The first cut can keep a single lock and a modest table so the SSH debug path does not move under us. The struct is what makes the later table large. A per-TCB lock, or a hashed set of locks, lands when one global lock shows up in a many-connection poll. That is part of the product shape, and it is not the first patch.

`net_lo` and UDP stay on their current tables until the TCP split is in and the SSH baseline keys still pass. They get the same rule: small control block, buffer only while data is queued.

## Order of work

Each step is one writer file, `kernel/net/net_tcp.c`, and keeps the current Dual DoD B SSH baseline (`docs/FLYLOG.md` current stamp, plus `Server listening`, accept, and USER fork when those keys are present). Losing them is a revert. No stamp bump. No second agent on this file.

1. **Copy path.** Replace the per-byte loops in `push_rx` and `net_tcp_recv` with span `memcpy`. Drop `g_lockT` before the copy into the caller. Same 5648-byte struct. This makes the bytes we already move cheaper, for SSH and for any later server.
2. **Split the struct.** Listen, closed, and idle established slots lose `aRx` and `aRtx`. Rings come from a pool, 32 KB cap, at least 3000 bytes while a KEX is queued, released when the queue is empty. Advertised window follows the attached ring. Re-score against the current SSH baseline. On virtio, a transfer larger than 4 KB must not stall on a zero window.
3. **Grow the TCB table on its own.** After the split, raise the TCB count in its own change. The ring pool stays sized for concurrent active flows. A unit check creates many idle sockets and shows the resident cost tracking `N * sizeof(tcp_tcb)`, not `N * 5648`. SSH still fits; the extra slots are for the HTTP servers this kernel is for.
4. **Lock, after the login path is stable.** Replace the single `g_lockT` with a per-TCB or hashed lock once poll walks a large idle table. Checksums stay software unless the operator names an offload retry. SACK and a wider retransmit queue are the throughput follow-on for many active flows, not for the idle-size goal.

Placement of the code (this kernel file, or later a userspace stack behind the same syscall and the UDX door) does not change the byte budget. The budget is the TCB and the on-demand ring. Drivers stay in userspace either way.

## Out of scope

- Adopting their guest runtime, DPDK, or `AF_XDP`. We are the kernel. The NIC path is the UDX door. A busy-poll core fights the two-physical-core floor.
- Importing smoltcp (Rust) or lwIP sources. The listen-versus-active split is the idea. The code stays ours, dual MIT OR Apache-2.0.
- Linux, FreeBSD, or illumos headers. Those trees are GPL or CDDL.
- Rewriting OpenSSH, relinking `abandoned/user/sshd`, or treating a smaller `sizeof` as Dual DoD B.
- Merging `net_lo` into `net_tcp`, checksum offload, SACK, or a new lock in the same change as the split.
- A fly stamp.

## How to tell it worked

- `nm -S` on `net_tcp.o`: the TCB table is about `N * 192` bytes. The ring pool is separate and stays uncharged for a listen or idle socket.
- A loop that opens many idle connections grows memory by about one TCB each, and releasing them returns the rings.
- Current SSH baseline keys (`Server listening`, accept, USER fork when present) still pass. SSH is still the debug path that has to keep working while the table grows.
- A virtio transfer of at least 64 KB completes without the peer window stuck at 0 after 4096 bytes.
- Host login is still the close condition for Dual DoD B. A smaller socket is not that close.
