// SPDX-License-Identifier: GPL-2.0-or-later
// Entry point of ExeSqueeze.Engine. It takes the same arguments as UPX.
// One process handles one operation, so UPX global state never leaks between jobs.

#if defined(_MSC_VER)
int __cdecl upx_cli_main(int argc, char *argv[]);
#else
int upx_cli_main(int argc, char *argv[]);
#endif

int main(int argc, char *argv[])
{
    return upx_cli_main(argc, argv);
}
