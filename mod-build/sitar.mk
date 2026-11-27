######################################
#
# sitar
#
######################################

# Buildroot recipe for mod-plugin-builder and the MOD Cloud Builder
# (builder.mod.audio/buildroot). Upload this file as is: the builder takes the
# bundle name from the file name. `make release` bumps the tag below.

SITAR_VERSION = v0.5.1
SITAR_SITE = https://github.com/stefdoerr/sitar.git
SITAR_SITE_METHOD = git
SITAR_GIT_SUBMODULES = y
SITAR_BUNDLES = sitar.lv2

# needed for submodules support (dpf)
SITAR_PRE_DOWNLOAD_HOOKS += MOD_PLUGIN_BUILDER_DOWNLOAD_WITH_SUBMODULES

SITAR_TARGET_MAKE = $(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(MAKE) -C $(@D) PLUGIN_FORMATS=lv2

define SITAR_BUILD_CMDS
	$(SITAR_TARGET_MAKE)
endef

define SITAR_INSTALL_TARGET_CMDS
	install -d $(TARGET_DIR)/usr/lib/lv2
	cp -rL $(@D)/bin/sitar.lv2 $(TARGET_DIR)/usr/lib/lv2/
endef

$(eval $(generic-package))
