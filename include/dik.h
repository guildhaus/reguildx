/* dik.h -- the game's key codes: the PC keyboard's scan codes (set 1, 0x80 added for the extended keys) under
   DirectInput's DIK_* names. kb_Down / kb_Hit_str are indexed by them, dii_Last holds one; src/sdl3/sdl3_input.c
   maps SDL's keys to them. */
#ifndef DIK_H_INCLUDED
#define DIK_H_INCLUDED

#define DIK_ESCAPE 0x01
#define DIK_1 0x02
#define DIK_2 0x03
#define DIK_3 0x04
#define DIK_4 0x05
#define DIK_5 0x06
#define DIK_6 0x07
#define DIK_7 0x08
#define DIK_8 0x09
#define DIK_9 0x0a
#define DIK_0 0x0b
#define DIK_MINUS 0x0c
#define DIK_EQUALS 0x0d
#define DIK_BACK 0x0e
#define DIK_TAB 0x0f
#define DIK_Q 0x10
#define DIK_W 0x11
#define DIK_E 0x12
#define DIK_R 0x13
#define DIK_T 0x14
#define DIK_Y 0x15
#define DIK_U 0x16
#define DIK_I 0x17
#define DIK_O 0x18
#define DIK_P 0x19
#define DIK_LBRACKET 0x1a
#define DIK_RBRACKET 0x1b
#define DIK_RETURN 0x1c
#define DIK_LCONTROL 0x1d
#define DIK_A 0x1e
#define DIK_S 0x1f
#define DIK_D 0x20
#define DIK_F 0x21
#define DIK_G 0x22
#define DIK_H 0x23
#define DIK_J 0x24
#define DIK_K 0x25
#define DIK_L 0x26
#define DIK_SEMICOLON 0x27
#define DIK_APOSTROPHE 0x28
#define DIK_GRAVE 0x29
#define DIK_LSHIFT 0x2a
#define DIK_BACKSLASH 0x2b
#define DIK_Z 0x2c
#define DIK_X 0x2d
#define DIK_C 0x2e
#define DIK_V 0x2f
#define DIK_B 0x30
#define DIK_N 0x31
#define DIK_M 0x32
#define DIK_COMMA 0x33
#define DIK_PERIOD 0x34
#define DIK_SLASH 0x35
#define DIK_RSHIFT 0x36
#define DIK_MULTIPLY 0x37 /* the numpad's */
#define DIK_LMENU 0x38    /* left Alt */
#define DIK_SPACE 0x39
#define DIK_CAPITAL 0x3a
#define DIK_F1 0x3b
#define DIK_F2 0x3c
#define DIK_F3 0x3d
#define DIK_F4 0x3e
#define DIK_F5 0x3f
#define DIK_F6 0x40
#define DIK_F7 0x41
#define DIK_F8 0x42
#define DIK_F9 0x43
#define DIK_F10 0x44
#define DIK_NUMLOCK 0x45
#define DIK_SCROLL 0x46
#define DIK_NUMPAD7 0x47
#define DIK_NUMPAD8 0x48
#define DIK_NUMPAD9 0x49
#define DIK_SUBTRACT 0x4a /* the numpad's */
#define DIK_NUMPAD4 0x4b
#define DIK_NUMPAD5 0x4c
#define DIK_NUMPAD6 0x4d
#define DIK_ADD 0x4e /* the numpad's */
#define DIK_NUMPAD1 0x4f
#define DIK_NUMPAD2 0x50
#define DIK_NUMPAD3 0x51
#define DIK_NUMPAD0 0x52
#define DIK_DECIMAL 0x53
#define DIK_OEM_102 0x56 /* the key left of Z on ISO keyboards */
#define DIK_F11 0x57
#define DIK_F12 0x58
#define DIK_F13 0x64
#define DIK_F14 0x65
#define DIK_F15 0x66
#define DIK_KANA 0x70
#define DIK_ABNT_C1 0x73
#define DIK_CONVERT 0x79
#define DIK_NOCONVERT 0x7b
#define DIK_YEN 0x7d
#define DIK_NUMPADEQUALS 0x8d
#define DIK_PREVTRACK 0x90
#define DIK_NEXTTRACK 0x99
#define DIK_NUMPADENTER 0x9c
#define DIK_RCONTROL 0x9d
#define DIK_MUTE 0xa0
#define DIK_PLAYPAUSE 0xa2
#define DIK_MEDIASTOP 0xa4
#define DIK_VOLUMEDOWN 0xae
#define DIK_VOLUMEUP 0xb0
#define DIK_NUMPADCOMMA 0xb3
#define DIK_DIVIDE 0xb5 /* the numpad's */
#define DIK_SYSRQ 0xb7  /* Print Screen */
#define DIK_RMENU 0xb8  /* right Alt (AltGr) */
#define DIK_PAUSE 0xc5
#define DIK_HOME 0xc7
#define DIK_UP 0xc8
#define DIK_PRIOR 0xc9 /* Page Up */
#define DIK_LEFT 0xcb
#define DIK_RIGHT 0xcd
#define DIK_END 0xcf
#define DIK_DOWN 0xd0
#define DIK_NEXT 0xd1 /* Page Down */
#define DIK_INSERT 0xd2
#define DIK_DELETE 0xd3
#define DIK_LWIN 0xdb
#define DIK_RWIN 0xdc
#define DIK_APPS 0xdd
#define DIK_POWER 0xde
#define DIK_SLEEP 0xdf

#endif
