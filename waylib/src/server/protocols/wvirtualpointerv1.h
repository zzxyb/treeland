// Copyright (C) 2026 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: Apache-2.0 OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#pragma once

#include <wserver.h>

struct wlr_virtual_pointer_v1_new_pointer_event;
Q_MOC_INCLUDE("wlr_all.h")

WAYLIB_SERVER_BEGIN_NAMESPACE

class WAYLIB_SERVER_EXPORT WVirtualPointerManagerV1 : public QObject, public WServerInterface, public WObject
{
    Q_OBJECT
public:
    ~WVirtualPointerManagerV1() override;
    QByteArrayView interfaceName() const override;

Q_SIGNALS:
    void newVirtualPointer(wlr_virtual_pointer_v1_new_pointer_event *event);

protected:
    void create(WServer *server) override;
    void destroy(WServer *server) override;
    wl_global *global() const override;
};

WAYLIB_SERVER_END_NAMESPACE
