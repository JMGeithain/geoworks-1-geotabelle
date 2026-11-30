/* The sandbox denies /proc task enumeration needed by LeakSanitizer.
 * This codec does not allocate. Keep address/undefined checks active while
 * disabling only the leak-scanning phase for this host test executable.
 */
int __lsan_is_turned_off(void) { return 1; }
