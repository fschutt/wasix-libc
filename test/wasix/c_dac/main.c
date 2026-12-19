// Engine-only (proc_groups_get/set, path_access, fd_chown, path_chown,
// and the engine's permission checks): supplementary groups, access and
// chown with Linux's rules. test.sh runs it as the default user, who may
// not set groups, and as root, who sets up files and then drops to 1234.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define DIR_ "/tmp/c_dac"

static int line_failed(int line, const char *what)
{
    printf("line %d: %s: %s\n", line, what, strerror(errno));
    return 1;
}

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond))                                                            \
            return line_failed(__LINE__, #cond);                                \
    } while (0)

#define EXPECT(call, err)                                                       \
    do {                                                                        \
        errno = 0;                                                              \
        if ((call) != -1 || errno != (err)) {                                   \
            printf("line %d: %s: errno %d, want %d\n", __LINE__, #call, errno, err); \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static int make(const char *path, mode_t mode)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, mode);
    if (fd < 0 || write(fd, "x", 1) != 1 || close(fd) != 0)
        return -1;
    return 0;
}

static int as_user(void)
{
    gid_t g[4];
    CHECK(getgroups(0, NULL) == 0 && getgroups(4, g) == 0);
    EXPECT(setgroups(1, g), EPERM);
    EXPECT(getgroups(-1, g), EINVAL);
    EXPECT(faccessat(AT_FDCWD, "/tmp", 99, 0), EINVAL);
    EXPECT(faccessat(AT_FDCWD, "/tmp", R_OK, 0x40), EINVAL);
    // The own file: any group but the own ones is EPERM.
    CHECK(make("/tmp/c_dac_user", 0644) == 0);
    CHECK(chown("/tmp/c_dac_user", -1, getegid()) == 0);
    EXPECT(chown("/tmp/c_dac_user", -1, 4242), EPERM);
    EXPECT(chown("/tmp/c_dac_user", 0, -1), EPERM);
    CHECK(unlink("/tmp/c_dac_user") == 0);
    return 0;
}

static int as_root(void)
{
    struct stat st;
    gid_t g[4];
    const gid_t mine[2] = {4242, 4243};

    // Groups: set, count, read back; a too small buffer is EINVAL.
    CHECK(setgroups(2, mine) == 0);
    CHECK(getgroups(0, NULL) == 2);
    EXPECT(getgroups(1, g), EINVAL);
    CHECK(getgroups(4, g) == 2 && g[0] == 4242 && g[1] == 4243);

    umask(0);
    CHECK(mkdir(DIR_, 01777) == 0 && chmod(DIR_, 01777) == 0);
    CHECK(make(DIR_ "/secret", 0600) == 0);
    CHECK(make(DIR_ "/none", 0000) == 0);
    CHECK(make(DIR_ "/group", 0640) == 0);
    CHECK(make(DIR_ "/plain", 0644) == 0);
    CHECK(make(DIR_ "/tool", 0755) == 0);
    CHECK(mkdir(DIR_ "/closed", 0700) == 0);
    CHECK(make(DIR_ "/closed/inner", 0644) == 0);
    CHECK(chmod(DIR_ "/closed", 0600) == 0);

    // Root passes every check, except X on a file with no x bit.
    int fd = open(DIR_ "/none", O_RDONLY);
    CHECK(fd >= 0 && close(fd) == 0);
    CHECK(access(DIR_ "/none", R_OK | W_OK) == 0);
    EXPECT(access(DIR_ "/plain", X_OK), EACCES);
    CHECK(access(DIR_ "/tool", X_OK) == 0);
    CHECK(access(DIR_ "/closed/inner", R_OK) == 0);
    EXPECT(access(DIR_ "/missing", F_OK), ENOENT);

    // chown as root: any ids; -1 keeps one.
    CHECK(chown(DIR_ "/group", 0, 4242) == 0);
    CHECK(stat(DIR_ "/group", &st) == 0 && st.st_uid == 0 && st.st_gid == 4242);
    CHECK(make(DIR_ "/given", 0644) == 0 && chown(DIR_ "/given", 1234, -1) == 0);
    CHECK(stat(DIR_ "/given", &st) == 0 && st.st_uid == 1234 && st.st_gid == getegid());
    fd = open(DIR_ "/plain", O_RDONLY);
    CHECK(fd >= 0 && fchown(fd, 77, 88) == 0 && fstat(fd, &st) == 0);
    CHECK(st.st_uid == 77 && st.st_gid == 88 && fchown(fd, 0, 0) == 0 && close(fd) == 0);
    CHECK(symlink("plain", DIR_ "/link") == 0);
    CHECK(fchownat(AT_FDCWD, DIR_ "/link", 0, 0, 0) == 0);
    EXPECT(fchownat(AT_FDCWD, DIR_ "/link", 0, 0, 0x40), EINVAL);

    // AT_EACCESS: real uid 0, effective 1234.
    CHECK(seteuid(1234) == 0);
    CHECK(access(DIR_ "/secret", R_OK) == 0);
    EXPECT(faccessat(AT_FDCWD, DIR_ "/secret", R_OK, AT_EACCESS), EACCES);
    CHECK(seteuid(0) == 0);

    // Drop to 1234 for good; the groups stay.
    CHECK(setresgid(1234, 1234, 1234) == 0 && setresuid(1234, 1234, 1234) == 0);
    CHECK(getgroups(4, g) == 2);
    EXPECT(setgroups(0, NULL), EPERM);

    EXPECT(open(DIR_ "/secret", O_RDONLY), EACCES);
    EXPECT(access(DIR_ "/secret", R_OK), EACCES);
    CHECK(access(DIR_ "/secret", F_OK) == 0);
    // Readable through the supplementary group 4242, not writable.
    fd = open(DIR_ "/group", O_RDONLY);
    CHECK(fd >= 0 && close(fd) == 0);
    EXPECT(open(DIR_ "/group", O_WRONLY), EACCES);
    EXPECT(access(DIR_ "/group", W_OK), EACCES);
    // A directory without x cannot be searched.
    EXPECT(open(DIR_ "/closed/inner", O_RDONLY), EACCES);
    // Truncate needs w.
    EXPECT(truncate(DIR_ "/plain", 0), EACCES);
    EXPECT(open(DIR_ "/plain", O_RDONLY | O_TRUNC), EACCES);

    // The sticky directory: another user's file is EPERM, the own is fine.
    EXPECT(unlink(DIR_ "/plain"), EPERM);
    CHECK(make(DIR_ "/mine", 0644) == 0);
    CHECK(stat(DIR_ "/mine", &st) == 0 && st.st_uid == 1234 && st.st_gid == 1234);
    // chown as the owner: the group may become a supplementary group.
    CHECK(chown(DIR_ "/mine", -1, 4243) == 0);
    CHECK(stat(DIR_ "/mine", &st) == 0 && st.st_gid == 4243);
    EXPECT(chown(DIR_ "/mine", -1, 999), EPERM);
    EXPECT(chown(DIR_ "/mine", 0, -1), EPERM);
    EXPECT(chown(DIR_ "/secret", -1, 4242), EPERM);
    fd = open(DIR_ "/mine", O_RDONLY);
    CHECK(fd >= 0 && fchown(fd, 1234, 1234) == 0 && close(fd) == 0);
    CHECK(unlink(DIR_ "/mine") == 0);
    return 0;
}

int main(void)
{
    int r = getuid() == 0 ? as_root() : as_user();
    if (r == 0)
        printf("ok\n");
    return r;
}
