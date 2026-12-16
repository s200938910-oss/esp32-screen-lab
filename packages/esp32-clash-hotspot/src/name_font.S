.section .rodata.name_font,"a",@progbits
.global hotspot_name_font
.type hotspot_name_font,@object
.balign 2
hotspot_name_font:
.incbin "assets/name_font.bin"
.size hotspot_name_font, .-hotspot_name_font
