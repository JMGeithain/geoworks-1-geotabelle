/* The restricted runner does not expose /proc for LeakSanitizer. The core
 * does not allocate; retain ASan/UBSan and disable only the unsupported
 * leak-scanning phase via its documented process hook. Test executable only.
 */
int __lsan_is_turned_off(void)
{
    return 1;
}
