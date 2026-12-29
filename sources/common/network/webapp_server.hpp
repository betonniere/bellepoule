// Copyright (C) 2009 Yannick Le Roux.
// This file is part of BellePoule.
//
//   BellePoule is free software: you can redistribute it and/or modify
//   it under the terms of the GNU General Public License as published by
//   the Free Software Foundation, either version 3 of the License, or
//   (at your option) any later version.
//
//   BellePoule is distributed in the hope that it will be useful,
//   but WITHOUT ANY WARRANTY; without even the implied warranty of
//   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//   GNU General Public License for more details.
//
//   You should have received a copy of the GNU General Public License
//   along with BellePoule.  If not, see <http://www.gnu.org/licenses/>.

#pragma once

#include <libwebsockets.h>
#include <glib.h>

#include "util/object.hpp"
#include "http_server.hpp"

namespace Net
{
  // HTTPS server hosting the web referee application, and WebSocket endpoint
  // through which the web referees exchange (encrypted) messages with BellePoule.
  class WebAppServer : public Object
  {
    public:
      struct Listener
      {
        virtual void OnWebAppServerState (WebAppServer *server,
                                          gboolean      in_progress,
                                          gboolean      on) = 0;
      };

      WebAppServer (Listener *listener);

      void Start ();

      void Stop ();

      // Thread safe. Messages for a referee who is not connected are kept
      // until he reconnects.
      static void PostToReferee (guint        referee_ref,
                                 const gchar *iv_b64,
                                 const gchar *cypher_b64);

    private:
      struct Client
      {
        struct lws *_wsi;
        guint       _referee_ref;
        GString    *_input;
      };

      struct IncomingMessage
      {
        WebAppServer *_server;
        guint         _referee_ref;
        gchar        *_iv;
        gchar        *_cypher;
      };

      static const guint MAX_PENDING_MESSAGES = 100;
      static const gsize MAX_FRAME_SIZE       = 64 * 1024;

      static GMutex        _mailbox_mutex;
      static GHashTable   *_mailbox;
      static WebAppServer *_instance;

      Listener             *_listener;
      HttpServer::Listener *_message_listener;
      GThread              *_thread;
      GMutex                _start_mutex;
      GCond                 _start_cond;
      gboolean              _start_done;
      gboolean              _running;
      struct lws_context   *_context;
      GList                *_clients;
      gchar                *_www_directory;
      gchar                *_poulerepeater_directory;
      gchar                *_ip_address;

      ~WebAppServer () override;

      static gpointer ThreadFunction (WebAppServer *server);

      gboolean CreateContext ();

      static gchar *PopPendingMessage (guint referee_ref);

      static gboolean HasPendingMessage (guint referee_ref);

      void OnFrame (Client *client,
                    gchar  *text);

      static gboolean OnIncomingMessage (IncomingMessage *incoming);

      static int OnWebSocketEvent (struct lws                *wsi,
                                   enum lws_callback_reasons  reason,
                                   void                      *user,
                                   void                      *in,
                                   size_t                     len);
  };
}
