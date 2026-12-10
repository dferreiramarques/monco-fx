// Embeds the UI fonts (SIL Open Font License, see fonts/OFL-*.txt) into the binary.
#ifdef _WIN32
# define KAPPA_RODATA ".section .rdata,\"dr\"\n"
#else
# define KAPPA_RODATA ".section .rodata\n"
#endif
__asm__(KAPPA_RODATA
        ".balign 16\n.global kappa_font_lobster\nkappa_font_lobster:\n.incbin \"fonts/Lobster-Regular.ttf\"\n"
        ".global kappa_font_lobster_end\nkappa_font_lobster_end:\n"
        ".balign 16\n.global kappa_font_fira\nkappa_font_fira:\n.incbin \"fonts/FiraSans-SemiBold.ttf\"\n"
        ".global kappa_font_fira_end\nkappa_font_fira_end:\n"
        ".text\n");
