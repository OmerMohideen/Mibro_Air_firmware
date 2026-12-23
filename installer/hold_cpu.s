.syntax unified
.thumb
cpsid i
ldr r0,=0x400E0024
ldr r1,[r0]
orr r1,r1,#0x08000000
str r1,[r0]
b .
.ltorg
