// Copyright (C) 2026 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: Apache-2.0 OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "wvirtualpointerv1.h"

#include <wlr_all.h>
#include <wscoplistener.h>

WAYLIB_SERVER_BEGIN_NAMESPACE

WVirtualPointerManagerV1::~WVirtualPointerManagerV1()
{
    teardown();
}

QByteArrayView WVirtualPointerManagerV1::interfaceName() const
{
    return "zwlr_virtual_pointer_manager_v1";
}

void WVirtualPointerManagerV1::create(WServer *server)
{
    auto *manager = wlr_virtual_pointer_manager_v1_create(server->handle());
    m_handle = manager;
    if (manager)
        listeners()->add(&manager->events.new_virtual_pointer, this,
                         &WVirtualPointerManagerV1::newVirtualPointer);
}

void WVirtualPointerManagerV1::destroy(WServer *)
{
    if (ownsSocket() && m_handle)
        wlr_virtual_pointer_manager_v1_destroy(nativeInterface<wlr_virtual_pointer_manager_v1>(), false);

    m_handle = nullptr;
}

wl_global *WVirtualPointerManagerV1::global() const
{
    auto *manager = nativeInterface<wlr_virtual_pointer_manager_v1>();
    return manager ? manager->global : nullptr;
}

WAYLIB_SERVER_END_NAMESPACE
