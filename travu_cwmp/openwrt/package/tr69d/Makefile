include $(TOPDIR)/rules.mk

PKG_NAME:=tr69d
PKG_VERSION:=0.1.0
PKG_RELEASE:=1
PKG_LICENSE:=MIT

PKG_BUILD_DIR:=$(BUILD_DIR)/$(PKG_NAME)-$(PKG_VERSION)

include $(INCLUDE_DIR)/package.mk
include $(INCLUDE_DIR)/cmake.mk

define Package/tr69d
  SECTION:=net
  CATEGORY:=Network
  TITLE:=TRAVU TR-069/CWMP CPE services
  DEPENDS:=+libcurl +libxml2 +libuci +libubox +libstdcpp +libopenssl +libpthread
  CONFLICTS:=cwmpd
endef

define Package/tr69d/description
  TRAVU mock project CPE implementation for GenieACS. The package installs
  tr69d, transformer, and connreqd as separate OpenWrt services.
endef

define Build/Prepare
	$(RM) -r $(PKG_BUILD_DIR)
	mkdir -p $(PKG_BUILD_DIR)
	$(CP) $(CURDIR)/src/. $(PKG_BUILD_DIR)/
endef

define Package/tr69d/conffiles
/etc/config/omdw_cwmpd
endef

define Package/tr69d/install
	$(INSTALL_DIR) $(1)/usr/sbin
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/tr69d $(1)/usr/sbin/tr69d
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/transformer $(1)/usr/sbin/transformer
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/connreqd $(1)/usr/sbin/connreqd
	$(INSTALL_BIN) ./files/trg $(1)/usr/sbin/trg
	$(INSTALL_BIN) ./files/trs $(1)/usr/sbin/trs

	$(INSTALL_DIR) $(1)/etc/init.d
	$(INSTALL_BIN) ./files/transformer.init $(1)/etc/init.d/transformer
	$(INSTALL_BIN) ./files/tr69d.init $(1)/etc/init.d/tr69d
	$(INSTALL_BIN) ./files/connreqd.init $(1)/etc/init.d/connreqd

	$(INSTALL_DIR) $(1)/etc/config
	$(INSTALL_CONF) ./files/omdw_cwmpd.config $(1)/etc/config/omdw_cwmpd
endef

$(eval $(call BuildPackage,tr69d))
