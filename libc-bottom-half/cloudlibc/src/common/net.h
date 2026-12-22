// Copyright (c) 2015-2016 Nuxi, https://nuxi.nl/
//
// SPDX-License-Identifier: BSD-2-Clause

#ifndef COMMON_NET_H
#define COMMON_NET_H

#include <sys/socket.h>
#include <__struct_sockaddr_in.h>
#include <__struct_sockaddr_in6.h>
#include <__struct_sockaddr_un.h>
#include <errno.h>

#include <wasi/api.h>
#include <string.h>
#include <stdint.h>
#include <netinet/in.h>
#include <unistd.h>

#ifndef MIN
#define MIN(a,b) ((a)<(b) ? (a) : (b))
#endif

static inline int is_wasi_port_ok() {
  // check if wasi port in sockaddr is not byte swapped already.
  // To find out: create a socket, bind to a port, read back and check the port
  // in case of error, return 1 as default
  int sock = socket(AF_INET, SOCK_STREAM, 0);
  if(sock<0)
    return 1;
  struct sockaddr_in addr = {0};
  addr.sin_family = AF_INET;
  addr.sin_port = 9000;
  if(bind(sock, (struct sockaddr *)&addr, sizeof(addr))<0) {
    close(sock);
    return 1;
  }
  // readback the address
  __wasi_addr_port_t local_addr;
  if(__wasi_sock_addr_local(sock, &local_addr)!=0) {
    close(sock);
    return 1;
  }
  close(sock);
  return (local_addr.u.inet4.port==10275); //10275 is 9000 with swapped bytes
}

/// Converts a WASI address into a socket address
static inline int wasi_to_sockaddr(const struct __wasi_addr_port_t *restrict peer_addr, struct sockaddr *restrict addr, socklen_t *restrict addrlen) {
  // This test needs to be here because some older versions of wasmer report the port as big-endian
  static int tested = 0;
  static int need_revert = 1;
  if(!tested && addr) {
    tested = 1;
    need_revert = is_wasi_port_ok();
  }
  if (addr != NULL) {
    memset(addr, 0, *addrlen);
    if (peer_addr->tag == __WASI_ADDRESS_FAMILY_INET4) {
      struct sockaddr_in addr4;
      addr4.sin_family = AF_INET;
      addr4.sin_port = need_revert?htons(peer_addr->u.inet4.port):peer_addr->u.inet4.port;
      addr4.sin_addr.s_addr = *((in_addr_t*)&peer_addr->u.inet4.addr);
      memcpy(addr, &addr4, MIN(sizeof(struct sockaddr_in), *addrlen));
      *addrlen = sizeof(struct sockaddr_in);
    } else if (peer_addr->tag == __WASI_ADDRESS_FAMILY_INET6) {
      struct sockaddr_in6 addr6;
      addr6.sin6_family = AF_INET6;
      addr6.sin6_flowinfo = peer_addr->u.inet6.addr.flow_info1 << 16 | peer_addr->u.inet6.addr.flow_info0;
      addr6.sin6_scope_id = peer_addr->u.inet6.addr.scope_id1 << 16 | peer_addr->u.inet6.addr.scope_id0;;
      addr6.sin6_port = need_revert?htons(peer_addr->u.inet6.port):peer_addr->u.inet6.port;
      memcpy(&addr6.sin6_addr.s6_addr, &peer_addr->u.inet6.addr, sizeof(struct in6_addr));
      memcpy(addr, &addr6, MIN(sizeof(struct sockaddr_in6), *addrlen));
      *addrlen = sizeof(struct sockaddr_in6);
    } else if (peer_addr->tag == __WASI_ADDRESS_FAMILY_UNIX) {
      // The runtime reports the family only: an AF_UNIX name does not fit
      // __wasi_addr_port_t. This is an unnamed address, as Linux gives for
      // the peer of accept; getsockname and getpeername fetch the name with
      // the *_path calls (wasi_unix_name).
      sa_family_t family = AF_UNIX;
      memcpy(addr, &family, MIN(sizeof family, *addrlen));
      *addrlen = sizeof family;
    } else {
      addr->sa_family = AF_UNSPEC;
      *addrlen = sizeof(struct sockaddr);
    }
    return 0;
  }
  return -1;
}

/// True for an AF_UNIX address (bind and connect take it by name).
static inline int sockaddr_is_unix(const struct sockaddr *addr, socklen_t addrlen) {
  return addr != NULL && addrlen >= sizeof(sa_family_t) && addr->sa_family == AF_UNIX;
}

/// The name of an AF_UNIX address for the *_path calls. addrlen may cover
/// the whole structure (bind(s, &sun, sizeof sun)), so a path is the bytes
/// up to its first NUL within addrlen; a name that starts with NUL (Linux's
/// abstract namespace) is taken as given. Returns 0 or an errno value.
static inline int sockaddr_un_name(const struct sockaddr *addr, socklen_t addrlen, const uint8_t **name, size_t *len) {
  const size_t off = offsetof(struct sockaddr_un, sun_path);
  if (addrlen <= off || addrlen > sizeof(struct sockaddr_un)) {
    return EINVAL;
  }
  const struct sockaddr_un *addrun = (const struct sockaddr_un *)addr;
  size_t avail = (size_t)addrlen - off;
  size_t n = addrun->sun_path[0] == '\0' ? avail : strnlen(addrun->sun_path, avail);
  if (n > sizeof(addrun->sun_path) - 1) {
    return ENAMETOOLONG;
  }
  *name = (const uint8_t *)addrun->sun_path;
  *len = n;
  return 0;
}

/// getsockname and getpeername of an AF_UNIX socket: the name from
/// sock_addr_local_path or sock_addr_peer_path. As Linux: a path name
/// counts its NUL in addrlen, an abstract name does not, and an unnamed
/// socket has the family only. Returns 0 or an errno value.
static inline int wasi_unix_name(int fd, int peer, struct sockaddr *restrict addr, socklen_t *restrict addrlen) {
  struct sockaddr_un addrun;
  memset(&addrun, 0, sizeof addrun);
  addrun.sun_family = AF_UNIX;
  __wasi_size_t n = 0;
  uint8_t *buf = (uint8_t *)addrun.sun_path;
  __wasi_size_t cap = sizeof(addrun.sun_path) - 1;
  __wasi_errno_t error = peer ? __wasi_sock_addr_peer_path(fd, buf, cap, &n)
                              : __wasi_sock_addr_local_path(fd, buf, cap, &n);
  if (error != 0) {
    return error;
  }
  socklen_t full = sizeof(sa_family_t);
  if (n > 0) {
    full = offsetof(struct sockaddr_un, sun_path) + n + (addrun.sun_path[0] != '\0' ? 1 : 0);
  }
  memcpy(addr, &addrun, MIN(full, *addrlen));
  *addrlen = full;
  return 0;
}

/// Converts a socket address into a WASI address. Returns 0 or an errno
/// value (the callers store it in errno).
static inline int sockaddr_to_wasi(const struct sockaddr *restrict addr, const socklen_t addrlen, struct __wasi_addr_port_t *restrict peer_addr) {
  memset(peer_addr, 0, sizeof(struct __wasi_addr_port_t));
  if (addr == NULL || addrlen < sizeof(sa_family_t)) {
    return EINVAL;
  }
  if (addr->sa_family == AF_INET) {
    if (addrlen < sizeof(struct sockaddr_in)) {
      return EINVAL;
    }
    struct sockaddr_in *addr4 = (struct sockaddr_in *)addr;
    peer_addr->tag = __WASI_ADDRESS_FAMILY_INET4;
    peer_addr->u.inet4.port = ntohs(addr4->sin_port);
    *((in_addr_t*)&peer_addr->u.inet4.addr) = addr4->sin_addr.s_addr;
    return 0;
  } else if (addr->sa_family == AF_INET6) {
    if (addrlen < sizeof(struct sockaddr_in6)) {
      return EINVAL;
    }
    struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)addr;
    peer_addr->tag = __WASI_ADDRESS_FAMILY_INET6;
    peer_addr->u.inet6.port = ntohs(addr6->sin6_port);
    peer_addr->u.inet6.addr.flow_info1 = addr6->sin6_flowinfo >> 16;
    peer_addr->u.inet6.addr.flow_info0 = addr6->sin6_flowinfo & 0xffff;
    peer_addr->u.inet6.addr.scope_id1 = addr6->sin6_scope_id >> 16;
    peer_addr->u.inet6.addr.scope_id0 = addr6->sin6_scope_id & 0xffff;
    memcpy(&peer_addr->u.inet6.addr, &addr6->sin6_addr.s6_addr, sizeof(struct in6_addr));
    return 0;
  } else if (addr->sa_family == AF_UNIX) {
    // bind and connect send AF_UNIX names through the *_path calls. The
    // runtime has no AF_UNIX datagrams, so an address given to sendto or
    // sendmsg is refused as Linux refuses one on a stream socket.
    const uint8_t *name;
    size_t len;
    int error = sockaddr_un_name(addr, addrlen, &name, &len);
    return error != 0 ? error : EOPNOTSUPP;
  } else {
    return EAFNOSUPPORT;
  }
}

#endif
