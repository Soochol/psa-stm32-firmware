/*
******************************************************************************
**
**  File        : LinkerScript.ld
**
**  Author      : STM32CubeIDE
**
**  Abstract    : Linker script for STM32H7 series
**                1024Kbytes FLASH and 560Kbytes RAM
**
**                Set heap size, stack size and stack location according
**                to application requirements.
**
**                Set memory bank area and size if external memory is used.
**
**  Target      : STMicroelectronics STM32
**
**  Distribution: The file is distributed as is, without any warranty
**                of any kind.
**
*****************************************************************************
** @attention
**
** Copyright (c) 2025 STMicroelectronics.
** All rights reserved.
**
** This software is licensed under terms that can be found in the LICENSE file
** in the root directory of this software component.
** If no LICENSE file comes with this software, it is provided AS-IS.
**
****************************************************************************
*/

/* Entry Point */
ENTRY(Reset_Handler)

/* Highest address of the user mode stack */
_estack = ORIGIN(RAM_D1) + LENGTH(RAM_D1);    /* end of RAM */
/* Generate a link error if heap and stack don't fit into RAM */
_Min_Heap_Size = 0x400;      /* required amount of heap  */
_Min_Stack_Size = 0x6000; /* required amount of stack */

/* Specify the memory areas */
/* The application owns sectors 1..6 (768K at 0x08020000). Sector 0 holds the
 * bootloader (Bootloader/, env:stm32_bootloader), which jumps here and writes
 * update images here; sector 7 (0x080E0000..0x080FFFFF) is reserved for
 * non-volatile user config (see User/Edit/src/flash_cfg.c). Keeping both out
 * of the FLASH region makes the build fail loudly if code ever grows past
 * 768K, instead of silently overwriting either. The layout is shared with the
 * bootloader through Shared/fw_image.h. BOOT is listed for the reader only;
 * nothing is placed in it. */
MEMORY
{
  ITCMRAM (xrw)    		: ORIGIN = 0x00000000,   LENGTH = 64K
  DTCMRAM (xrw)    		: ORIGIN = 0x20000000,   LENGTH = 128K
  BOOT     (rx)    		: ORIGIN = 0x08000000,   LENGTH = 128K   /* Bootloader/, sector 0 */
  FLASH    (rx)    		: ORIGIN = 0x08020000,   LENGTH = 768K   /* sectors 1-6; Shared/fw_image.h */
  FLASH_CFG (r)         : ORIGIN = 0x080E0000,   LENGTH = 128K
  RAM_D1  (xrw)    		: ORIGIN = 0x24000000,   LENGTH = 320K
  RAM_D2  (xrw)    		: ORIGIN = 0x30000000,   LENGTH = 16K
  RAM_NOCACHE_D2 (xrw)	: ORIGIN = 0x30004000,   LENGTH = 16K
  RAM_D3  (xrw)    		: ORIGIN = 0x38000000,   LENGTH = 12K
  RAM_NOCACHE_D3 (xrw)	: ORIGIN = 0x38003000,   LENGTH = 4K
}

/* Define output sections */
SECTIONS
{
  /* The startup code goes first into FLASH */
  .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector)) /* Startup code */
    . = ALIGN(4);
  } >FLASH

  /* The program code and other data goes into FLASH */
  .text :
  {
    . = ALIGN(4);
    *(.text)           /* .text sections (code) */
    *(.text*)          /* .text* sections (code) */
    *(.glue_7)         /* glue arm to thumb code */
    *(.glue_7t)        /* glue thumb to arm code */
    *(.eh_frame)

    KEEP (*(.init))
    KEEP (*(.fini))

    . = ALIGN(4);
    _etext = .;        /* define a global symbols at end of code */
  } >FLASH

  /* Constant data goes into FLASH */
  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)         /* .rodata sections (constants, strings, etc.) */
    *(.rodata*)        /* .rodata* sections (constants, strings, etc.) */
    . = ALIGN(4);
  } >FLASH

  .ARM.extab : /* READONLY keyword removed for GCC 7.x compatibility */
  {
    *(.ARM.extab* .gnu.linkonce.armextab.*)
  } >FLASH
  .ARM : /* READONLY keyword removed for GCC 7.x compatibility */
  {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } >FLASH

  .preinit_array : /* READONLY keyword removed for GCC 7.x compatibility */
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  } >FLASH

  .init_array : /* READONLY keyword removed for GCC 7.x compatibility */
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
  } >FLASH

  .fini_array : /* READONLY keyword removed for GCC 7.x compatibility */
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
  } >FLASH

  /* used by the startup to initialize data */
  _sidata = LOADADDR(.data);

  /* Initialized data sections goes into RAM, load LMA copy after code */
  .data :
  {
    . = ALIGN(4);
    _sdata = .;        /* create a global symbol at data start */
    *(.data)           /* .data sections */
    *(.data*)          /* .data* sections */
    *(.RamFunc)        /* .RamFunc sections */
    *(.RamFunc*)       /* .RamFunc* sections */

    . = ALIGN(4);
    _edata = .;        /* define a global symbol at data end */
  } >RAM_D1 AT> FLASH

  /* Uninitialized data section */
  . = ALIGN(4);
  .bss :
  {
    /* This is used by the startup in order to initialize the .bss section */
    _sbss = .;         /* define a global symbol at bss start */
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)

    . = ALIGN(4);
    _ebss = .;         /* define a global symbol at bss end */
    __bss_end__ = _ebss;
  } >RAM_D1

  /* User_heap_stack section, used to check that there is enough RAM left */
  ._user_heap_stack :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >RAM_D1
  
  /* RAM_D2 */
  .my_d2_section (NOLOAD) :
  {
  	. = ALIGN(32);
  	*(.my_d2_section)
  	. = ALIGN(32);
  } >RAM_D2

  /* RAM_D3 */
  .my_d3_section (NOLOAD) :
  {
  	. = ALIGN(32);
  	*(.my_d3_section)
  	. = ALIGN(32);
  } >RAM_D3

  /* NOCACHE */
  .my_nocache_section (NOLOAD) :
  {
  	*(.my_nocache_section)
  } >RAM_NOCACHE_D2

  .my_nocache_d3 (NOLOAD) :
  {
  	*(.my_nocache_d3)
  } >RAM_NOCACHE_D3
  /* Remove information from the standard libraries */
  /DISCARD/ :
  {
    libc.a ( * )
    libm.a ( * )
    libgcc.a ( * )
  }

  .ARM.attributes 0 : { *(.ARM.attributes) }
}
