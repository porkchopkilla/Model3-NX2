# SPDX-License-Identifier: GPL-3.0-or-later
# Makes the linker script for Model3NX2 from the one of libounce (switch.ld):
# the variables and the constructors of the program's own files get a place of
# their own. See Src/OSD/Switch/StartAnew.h.
#
#   awk -v objects='*switch2/obj/*.o' -f program-ld.awk switch.ld > program.ld
#
# Ends with an error if libounce's script does not look as expected.

/^[ \t]*\.data[ \t]*:/ && !data {
	print "\t.program.data ALIGN(16) :"
	print "\t{"
	print "\t\tPROVIDE_HIDDEN( __program_data_start = . );"
	print "\t\t" objects "(.data .data.*)"
	print "\t\t. = ALIGN(16);"
	print "\t\tPROVIDE_HIDDEN( __program_data_end = . );"
	print "\t} :data\n"
	data = 1
}

/^[ \t]*\.bss[ \t]*:/ && !bss {
	print "\t.program.bss ALIGN(16) (NOLOAD) :"
	print "\t{"
	print "\t\tPROVIDE_HIDDEN( __program_bss_start = . );"
	print "\t\t" objects "(.bss .bss.* COMMON)"
	print "\t\t. = ALIGN(16);"
	print "\t\tPROVIDE_HIDDEN( __program_bss_end = . );"
	print "\t} :data\n"
	bss = 1
}

/KEEP\([ \t]*\*\(\.init_array \.ctors\)[ \t]*\)/ && !init {
	print "\t\tPROVIDE_HIDDEN( __program_init_start = . );"
	print "\t\tKEEP( " objects "(.init_array .ctors) )"
	print "\t\tPROVIDE_HIDDEN( __program_init_end = . );"
	init = 1
}

{ print }

END { exit data && bss && init ? 0 : 1 }
