#pragma once
#include <QGuiApplication>
#include <functional>
#include <utility>
#if defined(MMQT_HAVE_WAYLAND_RELATIVE) && defined(QT_FEATURE_wayland) && QT_FEATURE_wayland == 1
#include <wayland-client.h>
#include "relative-pointer-client.h"
#define MMQT_RELATIVE_MOUSE_IMPL 1
#endif
// Own only our protocol objects, never Qt's display or pointer. Use a private
// registry queue during synchronous discovery, not Qt's event queue.
class RelativeMouse final {
    std::function<void(double,double)> motion_;
#ifdef MMQT_RELATIVE_MOUSE_IMPL
    wl_display *display_=nullptr;
    wl_event_queue *queue_=nullptr;
    zwp_relative_pointer_manager_v1 *manager_=nullptr;
    zwp_relative_pointer_v1 *pointer_=nullptr;
    static void global(void *data,wl_registry *registry,uint32_t name,const char *interface,uint32_t){
        auto*self=static_cast<RelativeMouse*>(data);
        if(!self->manager_&&qstrcmp(interface,zwp_relative_pointer_manager_v1_interface.name)==0)
            self->manager_=static_cast<zwp_relative_pointer_manager_v1*>(wl_registry_bind(registry,name,&zwp_relative_pointer_manager_v1_interface,1));
    }
    static void removed(void*,wl_registry*,uint32_t){}
    static void moved(void *data,zwp_relative_pointer_v1*,uint32_t,uint32_t,wl_fixed_t dx,wl_fixed_t dy,wl_fixed_t,wl_fixed_t){
        auto*self=static_cast<RelativeMouse*>(data);if(self->motion_)self->motion_(wl_fixed_to_double(dx),wl_fixed_to_double(dy));
    }
#endif
public:
    RelativeMouse()=default;
    RelativeMouse(const RelativeMouse&)=delete;
    RelativeMouse&operator=(const RelativeMouse&)=delete;
    ~RelativeMouse(){stop();}
    bool start(std::function<void(double,double)> callback){
        stop();
#ifdef MMQT_RELATIVE_MOUSE_IMPL
        auto*native=qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
        if(!native||!native->display()||!native->pointer())return false;
        display_=native->display();queue_=wl_display_create_queue(display_);if(!queue_){stop();return false;}
        auto*wrapper=wl_proxy_create_wrapper(display_);if(!wrapper){stop();return false;}
        wl_proxy_set_queue(reinterpret_cast<wl_proxy*>(wrapper),queue_);
        auto*registry=wl_display_get_registry(static_cast<wl_display*>(wrapper));wl_proxy_wrapper_destroy(wrapper);
        if(!registry){stop();return false;}
        static const wl_registry_listener listener={global,removed};wl_registry_add_listener(registry,&listener,this);
        int result=wl_display_roundtrip_queue(display_,queue_);wl_registry_destroy(registry);
        if(result<0||!manager_){stop();return false;}
        pointer_=zwp_relative_pointer_manager_v1_get_relative_pointer(manager_,native->pointer());
        if(!pointer_){stop();return false;}
        static const zwp_relative_pointer_v1_listener listener2={moved};
        motion_=std::move(callback);zwp_relative_pointer_v1_add_listener(pointer_,&listener2,this);wl_display_flush(display_);return true;
#else
        Q_UNUSED(callback);return false;
#endif
    }
    void poll(){
#ifdef MMQT_RELATIVE_MOUSE_IMPL
        // Qt owns socket reading; only dispatch our own queued events.
        if(display_&&queue_)wl_display_dispatch_queue_pending(display_,queue_);
#endif
    }
    void stop(){motion_={};
#ifdef MMQT_RELATIVE_MOUSE_IMPL
        if(pointer_){zwp_relative_pointer_v1_destroy(pointer_);pointer_=nullptr;}
        if(manager_){zwp_relative_pointer_manager_v1_destroy(manager_);manager_=nullptr;}
        if(queue_){wl_event_queue_destroy(queue_);queue_=nullptr;}
        if(display_){wl_display_flush(display_);display_=nullptr;}
#endif
    }
};
