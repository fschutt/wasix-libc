#include <errno.h>
#include <common/net.h>
#include <sys/socket.h>

#include <assert.h>
#include <wasi/api.h>
#include <errno.h>
#include <string.h>

int getpeername(int socket, struct sockaddr *restrict addr, socklen_t *restrict addrlen) {
  __wasi_addr_port_t peer_addr;
  __wasi_errno_t error = __wasi_sock_addr_peer(socket, &peer_addr);
  if (error != 0) {
    errno = error;
    return -1;
  }

  if (peer_addr.tag == __WASI_ADDRESS_FAMILY_UNIX) {
    error = wasi_unix_name(socket, 1, addr, addrlen);
    if (error != 0) {
      errno = error;
      return -1;
    }
    return 0;
  }
  wasi_to_sockaddr(&peer_addr, addr, addrlen);
  return 0;
}
