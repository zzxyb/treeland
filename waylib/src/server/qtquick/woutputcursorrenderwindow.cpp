// Copyright (C) 2026 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: Apache-2.0 OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only

#include "woutputcursorrenderwindow.h"
#include "private/wabstractrenderwindow_p.h"
#include "woutput.h"
#include "private/woutputitem_p.h"
#include "wquickcursor.h"
#include <QQmlComponent>
#include <QQmlEngine>
#include "wimagebuffer.h"
#include "wsurface.h"

#include <QQuickRenderControl>
#include <drm_fourcc.h>
#include <wlr_all.h>

WAYLIB_SERVER_BEGIN_NAMESPACE

class WOutputCursorRenderWindowPrivate final : public WAbstractRenderWindowPrivate
{
public:
    explicit WOutputCursorRenderWindowPrivate(WOutput *target)
        : output(target)
    {
    }

    QSize cursorSize(const QSize &source) const;
    bool configureSwapchain(const QSize &size);
    bool available() const;
    bool setImage(wlr_texture *texture, const QSize &size, const QPoint &hotSpot,
                  const wlr_fbox &source = {}, wl_output_transform transform = WL_OUTPUT_TRANSFORM_NORMAL);
    WBufferUnlockPtr renderCursor(wlr_texture *texture, const QSize &size, const QSize &contentSize,
                                  const wlr_fbox &source, wl_output_transform transform);

    QPointer<WOutputCursor> cursor;
    QPointer<WQuickCursor> item;
    QPointer<WOutput> output;
    WUniquePointer<wlr_swapchain> swapchain;
    WBufferUnlockPtr image;
    bool active = false;
};

QSize WOutputCursorRenderWindowPrivate::cursorSize(const QSize &source) const
{
    auto *handle = output->handle();
    if (!handle->impl->get_cursor_sizes)
        return source;

    size_t count = 0;
    const auto *sizes = handle->impl->get_cursor_sizes(handle, &count);
    if (!count)
        return source;

    QSize best;
    for (size_t i = 0; i < count; ++i) {
        const QSize candidate(sizes[i].width, sizes[i].height);
        if (candidate.width() < source.width() || candidate.height() < source.height())
            continue;
        if (best.isEmpty() || candidate.width() * candidate.height() < best.width() * best.height())
            best = candidate;
    }
    return best;
}

bool WOutputCursorRenderWindowPrivate::configureSwapchain(const QSize &size)
{
    if (swapchain && swapchain->width == size.width() && swapchain->height == size.height())
        return true;

    // Each output negotiates its own alpha format and modifiers with the renderer.
    for (uint32_t format : { DRM_FORMAT_ARGB8888, DRM_FORMAT_ABGR8888 }) {
        wlr_swapchain *chain = nullptr;
        if (output->configureCursorSwapchain(size, format, &chain)) {
            swapchain.reset(chain);
            return true;
        }
    }
    return false;
}

WBufferUnlockPtr WOutputCursorRenderWindowPrivate::renderCursor(
    wlr_texture *texture, const QSize &size, const QSize &contentSize,
    const wlr_fbox &source, wl_output_transform transform)
{
    if (!texture || !configureSwapchain(size))
        return {};

    WBufferUnlockPtr target(wlr_swapchain_acquire(swapchain.get()));
    if (!target)
        return {};
    auto *pass = wlr_renderer_begin_buffer_pass(m_renderer, target.get(), nullptr);
    if (!pass)
        return {};

    wlr_render_rect_options clear{};
    clear.box = { 0, 0, size.width(), size.height() };
    clear.blend_mode = WLR_RENDER_BLEND_MODE_NONE;
    wlr_render_pass_add_rect(pass, &clear);

    wlr_render_texture_options draw{};
    draw.texture = texture;
    draw.src_box = source;
    draw.dst_box = { 0, 0, contentSize.width(), contentSize.height() };
    draw.transform = transform;
    draw.blend_mode = WLR_RENDER_BLEND_MODE_NONE;
    wlr_render_pass_add_texture(pass, &draw);
    if (!wlr_render_pass_submit(pass))
        return {};
    return target;
}

WOutputCursorRenderWindow::WOutputCursorRenderWindow(WOutput *output)
    : WAbstractRenderWindow(*new WOutputCursorRenderWindowPrivate(output), new QQuickRenderControl)
{
    initResources(output->renderer(), output->allocator());
    setFlags(Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus);
}

WOutputCursorRenderWindow::~WOutputCursorRenderWindow()
{
    clear();
    delete d_func()->item.data();
    delete renderControl();
}

bool WOutputCursorRenderWindow::loadCursor(WOutputCursor *cursor)
{
    Q_D(WOutputCursorRenderWindow);
    auto *owner = cursor->output();
    auto *object = owner->cursorDelegate()->createWithInitialProperties({
        {"outputCursor", QVariant::fromValue(cursor)},
        {"parent", QVariant::fromValue(contentItem())},
    }, qmlContext(owner));
    d->item = qobject_cast<WQuickCursor *>(object);
    if (!d->item) {
        delete object;
        return false;
    }
    d->cursor = cursor;
    object->setParent(contentItem());
    QQmlEngine::setObjectOwnership(object, QQmlEngine::CppOwnership);
    connect(d->item, &WQuickCursor::cursorImageChanged, this, &WOutputCursorRenderWindow::imageChanged);
    return true;
}

QQuickItem *WOutputCursorRenderWindow::cursorItem() const
{
    return d_func()->item;
}

bool WOutputCursorRenderWindow::syncCursor(bool imageChanged)
{
    Q_D(WOutputCursorRenderWindow);
    if (!d->cursor || !d->cursor->cursor() || !d->item || !d->item->valid())
        return false;

    auto *owner = d->cursor->output();
    const qreal scale = owner->devicePixelRatio();
    const QPoint position = ((d->cursor->cursor()->position() - owner->globalPosition()) * scale).toPoint();
    if (!imageChanged)
        return moveCursor(position);

    const QSize pixels = (d->item->size() * scale).toSize();
    if (pixels.isEmpty())
        return false;
    const QPoint hotSpot = (d->item->hotSpot() * scale).toPoint();
    if (auto *surface = d->item->cursorSurface()) {
        if (!present(surface, pixels, hotSpot, position))
            return false;
        if (surface->needsFrame())
            surface->notifyFrameDone();
        return true;
    }
    return present(d->item->cursorImage(), pixels, hotSpot, position);
}

bool WOutputCursorRenderWindow::event(QEvent *event)
{
    if (event->isInputEvent()) {
        event->ignore();
        return true;
    }
    return QQuickWindow::event(event);
}

bool WOutputCursorRenderWindow::active() const
{
    return d_func()->active;
}

void WOutputCursorRenderWindow::invalidateLayers()
{
    if (disableLayers())
        clear();
}

void WOutputCursorRenderWindow::clear()
{
    Q_D(WOutputCursorRenderWindow);
    auto *out = d->output ? d->output->handle() : nullptr;
    if (d->active && out && out->impl->set_cursor)
        out->impl->set_cursor(out, nullptr, 0, 0);
    d->active = false;
    d->image.reset();
}

bool WOutputCursorRenderWindowPrivate::available() const
{
    auto *out = output ? output->handle() : nullptr;
    return out && m_renderer && m_allocator && !disableLayers && !out->software_cursor_locks
        && out->impl->set_cursor && out->impl->move_cursor;
}

bool WOutputCursorRenderWindowPrivate::setImage(wlr_texture *texture, const QSize &size,
                                               const QPoint &hotSpot, const wlr_fbox &source,
                                               wl_output_transform transform)
{
    if (!texture || size.isEmpty())
        return false;
    auto *out = output->handle();
    const auto inverse = wlr_output_transform_invert(out->transform);
    wlr_box dest{ 0, 0, size.width(), size.height() };
    wlr_box_transform(&dest, &dest, inverse, size.width(), size.height());
    const QSize contentSize(dest.width, dest.height);
    const QSize planeSize = cursorSize(contentSize);
    if (planeSize.isEmpty())
        return false;
    auto target = renderCursor(texture, planeSize, contentSize, source,
                               wlr_output_transform_compose(transform, inverse));
    wlr_box hotspot{ hotSpot.x(), hotSpot.y(), 0, 0 };
    wlr_box_transform(&hotspot, &hotspot, inverse, size.width(), size.height());
    if (!target || !out->impl->set_cursor(out, target.get(), hotspot.x, hotspot.y))
        return false;
    image = std::move(target);
    active = true;
    return true;
}

bool WOutputCursorRenderWindow::present(const QImage &image, const QSize &size,
                                        const QPoint &hotSpot, const QPoint &position)
{
    Q_D(WOutputCursorRenderWindow);
    if (d->available() && !image.isNull()) {
        WBufferDropPtr buffer(WImageBufferImpl::create(image));
        WUniquePointer<wlr_texture> texture(wlr_texture_from_buffer(renderer(), buffer.get()));
        if (d->setImage(texture.get(), size, hotSpot))
            return moveCursor(position);
    }
    clear();
    return false;
}

bool WOutputCursorRenderWindow::present(WSurface *surface, const QSize &size,
                                        const QPoint &hotSpot, const QPoint &position)
{
    Q_D(WOutputCursorRenderWindow);
    if (d->available() && surface && surface->handle()) {
        auto *handle = surface->handle();
        wlr_fbox source{};
        wlr_surface_get_buffer_source_box(handle, &source);
        if (d->setImage(wlr_surface_get_texture(handle), size, hotSpot, source,
                        wlr_output_transform_invert(handle->current.transform)))
            return moveCursor(position);
    }
    clear();
    return false;
}

bool WOutputCursorRenderWindow::moveCursor(const QPoint &position)
{
    Q_D(WOutputCursorRenderWindow);
    if (d->active && d->available()) {
        auto *out = d->output->handle();
        if (out->impl->move_cursor(out, position.x(), position.y()))
            return true;
    }
    clear();
    return false;
}

WAYLIB_SERVER_END_NAMESPACE
