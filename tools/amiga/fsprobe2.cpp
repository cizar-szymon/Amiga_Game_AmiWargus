// AmiWargus: why does std::filesystem::exists() of a missing file hang? (follow-up of fsprobe.cpp)
// Runs one step given as the argument; every step prints before it runs. WinUAE only.
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;

int main(int argc, char **argv)
{
	const int step = argc > 1 ? atoi(argv[1]) : 0;
	const char *missing = "RAM:nothing-here";
	std::error_code ec;
	struct stat st;

	printf("step %d ... ", step);
	fflush(stdout);
	switch (step) {
		case 1: { int r = stat(missing, &st); printf("stat=%d errno=%d\n", r, errno); break; }
		case 2: { int r = lstat(missing, &st); printf("lstat=%d errno=%d\n", r, errno); break; }
		case 3: { int r = access(missing, F_OK); printf("access=%d errno=%d\n", r, errno); break; }
		case 4: { FILE *f = fopen(missing, "rb"); printf("fopen=%p errno=%d\n", (void *)f, errno); break; }
		case 5: { ec.assign(ENOENT, std::generic_category()); printf("assigned value=%d\n", ec.value()); break; }
		case 6: {
			ec.assign(ENOENT, std::generic_category());
			printf("ec==errc::no_such_file: %d\n", (int)(ec == std::errc::no_such_file_or_directory));
			break;
		}
		case 7: { ec.assign(ENOENT, std::generic_category()); printf("message=%s\n", ec.message().c_str()); break; }
		case 8: { fs::file_status s = fs::status(missing, ec); printf("status type=%d ec=%d\n", (int)s.type(), ec.value()); break; }
		case 9: { fs::file_status s = fs::symlink_status(missing, ec); printf("symlink_status type=%d ec=%d\n", (int)s.type(), ec.value()); break; }
		case 10: { bool e = fs::exists(missing, ec); printf("exists=%d ec=%d\n", (int)e, ec.value()); break; }
		case 11: { int r = stat("RAM:", &st); printf("stat RAM:=%d mode=%o\n", r, (unsigned)st.st_mode); break; }
		case 12: { printf("strerror=%s\n", strerror(ENOENT)); break; }
		default: printf("steps 1..12\n");
	}
	fflush(stdout);
	return 0;
}
