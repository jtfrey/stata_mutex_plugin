#
# Makefile
#
# GNU Makefile for building the Stata "mutex" plugin.
# The variables herein are chosen for a typical Linux
# system, but could be modified for Windows or Mac --
# see the plugin documentation at
#
#     https://www.stata.com/plugins/
#
# for more information.
#
# The stplugin.c and .h files are downloaded from that
# plugin website.  The mutex.c source is my own.
#
# The plugin can be built with just the `make` command;
# if successful, the `mutex.plugin` shared object file
# will be present in this directory.
# 

CC		= gcc
CFLAGS		= -fPIC
CPPFLAGS	= -DSYSTEM=OPUNIX
LDFLAGS		= -shared
LIBS		=

#
# The item being built (the plugin):
#
TARGET		= mutex.plugin

#
# The compiled object files required by the plugin:
#
OBJECTS		= stplugin.o mutex.o

#
##
#

#
# Link the objects -> the target (plugin):
#
$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(LIBS)

#
# Remove compiled object files and the target (plugin):
#
clean::
	$(RM) $(OBJECTS) $(TARGET)

#
# Compile a .c source file to produce its .o object file:
#
%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<
