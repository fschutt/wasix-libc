#include <errno.h>
#include <common/net.h>
#include <sys/socket.h>

#include <assert.h>
#include <wasi/api.h>
#include <errno.h>
#include <string.h>

int connect(int socket, const struct sockaddr *restrict addr, socklen_t addrlen) {
  if (sockaddr_is_unix(addr, addrlen)) {
    const uint8_t *name;
    size_t len;
    __wasi_errno_t error = sockaddr_un_name(addr, addrlen, &name, &len);
    if (error == 0) {
      error = __wasi_sock_connect_path(socket, name, len);
    }
    if (error != 0) {
      errno = error;
      return -1;
    }
    return 0;
  }
  __wasi_addr_port_t peer_addr;
  __wasi_errno_t error = sockaddr_to_wasi(addr, addrlen, &peer_addr);
  if (error != 0) {
    errno = error;
    return -1;
  }

  error = __wasi_sock_connect(socket, &peer_addr);
  if (error != 0) {
    errno = error;
    return -1;
  }

  return 0;
}
