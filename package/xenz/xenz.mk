# Copyright (C) 2026 Xyragen
# Proprietary Software
# All Rights Reserved.
#
# Use of this software is permitted only as authorized
# under an applicable license agreement.
#
# Unauthorized copying, modification, or redistribution
# of the source code is prohibited.

XENZ_VERSION = $(shell git -C $(BR2_EXTERNAL_XENZMIL_PATH)/../xenz-util rev-parse --short HEAD)
XENZ_SITE = $(BR2_EXTERNAL_XENZMIL_PATH)/../xenz-util
XENZ_SITE_METHOD = local
XENZ_DEPENDENCIES = libyaml
XENZ_CONF_OPTS = -DBUILD_TESTING=OFF

$(eval $(cmake-package))
