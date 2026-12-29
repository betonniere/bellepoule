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

#include <string.h>

#include "util/global.hpp"
#include "certificate.hpp"
#include "cryptor.hpp"
#include "message.hpp"
#include "ring.hpp"
#include "webapp_server.hpp"

namespace Net
{
  GMutex        WebAppServer::_mailbox_mutex;
  GHashTable   *WebAppServer::_mailbox  = nullptr;
  WebAppServer *WebAppServer::_instance = nullptr;

  // --------------------------------------------------------------------------------
  WebAppServer::WebAppServer (Listener *listener)
    : Object ("WebAppServer")
  {
    _listener         = listener;
    _message_listener = nullptr;
    _thread           = nullptr;
    _running          = FALSE;
    _context          = nullptr;
    _clients          = nullptr;
    _ip_address       = nullptr;
    _start_done       = FALSE;

    g_mutex_init (&_start_mutex);
    g_cond_init  (&_start_cond);

    _www_directory       = g_build_filename (Global::_www_static, "smartpoule", nullptr);
    _poulerepeater_directory = g_build_filename (Global::_www_static, "poulerepeater", nullptr);

    _instance = this;
  }

  // --------------------------------------------------------------------------------
  WebAppServer::~WebAppServer ()
  {
    Stop ();

    _instance = nullptr;

    g_free (_www_directory);
    g_free (_poulerepeater_directory);
    g_free (_ip_address);
    g_mutex_clear (&_start_mutex);
    g_cond_clear  (&_start_cond);
  }

  // --------------------------------------------------------------------------------
  void WebAppServer::Start ()
  {
    Stop ();

    _message_listener = Ring::_broker;

    g_free (_ip_address);
    _ip_address = g_strdup (Ring::_broker->GetIpV4Address ());

    _start_done = FALSE;
    _running    = TRUE;
    _thread     = g_thread_new ("WebAppServer",
                                (GThreadFunc) ThreadFunction,
                                this);

    // The context is created by the service thread: wait for the result
    g_mutex_lock (&_start_mutex);
    while (_start_done == FALSE)
    {
      g_cond_wait (&_start_cond, &_start_mutex);
    }
    g_mutex_unlock (&_start_mutex);

    if (_context == nullptr)
    {
      g_warning ("WebAppServer::Start: unable to listen on %s%s",
                 _ip_address,
                 Global::_https_port);
      Stop ();
    }

    _listener->OnWebAppServerState (this,
                                    FALSE,
                                    _context != nullptr);
  }

  // --------------------------------------------------------------------------------
  void WebAppServer::Stop ()
  {
    if (_thread)
    {
      _running = FALSE;

      if (_context)
      {
        lws_cancel_service (_context);
      }

      g_thread_join (_thread);
      _thread = nullptr;
    }
  }

  // --------------------------------------------------------------------------------
  gboolean WebAppServer::CreateContext ()
  {
    struct lws_context_creation_info  info;
    static struct lws_protocols       protocols[3];
    static struct lws_http_mount      mount;
    static struct lws_http_mount      poulerepeater_mount;
    static struct lws_protocol_vhost_options mime_wheel = { nullptr,      nullptr,     ".whl", "application/octet-stream" };
    static struct lws_protocol_vhost_options mime_exe   = { &mime_wheel,  nullptr,     ".exe", "application/octet-stream" };
    static struct lws_protocol_vhost_options mime_sh    = { &mime_exe,    nullptr,     ".sh",  "text/plain" };
    gchar                            *cert_path = nullptr;
    gchar                            *key_path  = nullptr;

    if (Certificate::Ensure (_ip_address,
                             &cert_path,
                             &key_path) == FALSE)
    {
      g_warning ("WebAppServer: unable to get a certificate");
      return FALSE;
    }

    memset (protocols, 0, sizeof (protocols));
    protocols[0].name     = "http";
    protocols[0].callback = lws_callback_http_dummy;
    protocols[1].name                  = "smartpoule";
    protocols[1].callback              = OnWebSocketEvent;
    protocols[1].per_session_data_size = sizeof (Client);
    protocols[1].user                  = this;

    memset (&mount, 0, sizeof (mount));
    mount.mountpoint     = "/smartpoule";
    mount.mountpoint_len = (unsigned char) strlen (mount.mountpoint);
    mount.origin         = _www_directory;
    mount.def            = "index.html";
    mount.origin_protocol = LWSMPRO_FILE;
    mount.mount_next      = &poulerepeater_mount;

    // Téléchargement de PouleRepeater depuis la machine de piste
    memset (&poulerepeater_mount, 0, sizeof (poulerepeater_mount));
    poulerepeater_mount.mountpoint      = "/poulerepeater";
    poulerepeater_mount.mountpoint_len  = (unsigned char) strlen (poulerepeater_mount.mountpoint);
    poulerepeater_mount.origin          = _poulerepeater_directory;
    poulerepeater_mount.def             = "index.html";
    poulerepeater_mount.origin_protocol = LWSMPRO_FILE;
    poulerepeater_mount.extra_mimetypes = &mime_sh;

    memset (&info, 0, sizeof (info));
    {
      const gchar *port = Global::_https_port;

      info.port = (port[0] == ':') ? (int) g_ascii_strtoull (&port[1], nullptr, 10) : 443;
    }
    info.iface                 = _ip_address;
    info.protocols             = protocols;
    // Les WebSockets sur HTTP/2 (Firefox) perdent les grosses trames : HTTP/1.1 uniquement
    info.alpn                  = "http/1.1";
    info.mounts                = &mount;
    info.options               = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;
    info.ssl_cert_filepath        = cert_path;
    info.ssl_private_key_filepath = key_path;
    info.gid                   = -1;
    info.uid                   = -1;
    info.user                  = this;

    _context = lws_create_context (&info);

    g_free (cert_path);
    g_free (key_path);

    return (_context != nullptr);
  }

  // --------------------------------------------------------------------------------
  gpointer WebAppServer::ThreadFunction (WebAppServer *server)
  {
    server->CreateContext ();

    g_mutex_lock (&server->_start_mutex);
    server->_start_done = TRUE;
    g_cond_signal (&server->_start_cond);
    g_mutex_unlock (&server->_start_mutex);

    if (server->_context)
    {
      while (server->_running)
      {
        lws_service (server->_context, 1000);
      }

      lws_context_destroy (server->_context);
      server->_context = nullptr;
    }

    return nullptr;
  }

  // --------------------------------------------------------------------------------
  void WebAppServer::PostToReferee (guint        referee_ref,
                                    const gchar *iv_b64,
                                    const gchar *cypher_b64)
  {
    gchar *frame = g_strdup_printf ("%s\n%s", iv_b64, cypher_b64);

    g_mutex_lock (&_mailbox_mutex);
    {
      GQueue *queue;

      if (_mailbox == nullptr)
      {
        _mailbox = g_hash_table_new (g_direct_hash,
                                     g_direct_equal);
      }

      queue = (GQueue *) g_hash_table_lookup (_mailbox,
                                              GUINT_TO_POINTER (referee_ref));
      if (queue == nullptr)
      {
        queue = g_queue_new ();
        g_hash_table_insert (_mailbox,
                             GUINT_TO_POINTER (referee_ref),
                             queue);
      }

      if (g_queue_get_length (queue) >= MAX_PENDING_MESSAGES)
      {
        g_free (g_queue_pop_head (queue));
      }
      g_queue_push_tail (queue, frame);
    }

    if (_instance && _instance->_context)
    {
      lws_cancel_service (_instance->_context);
    }
    g_mutex_unlock (&_mailbox_mutex);
  }

  // --------------------------------------------------------------------------------
  gchar *WebAppServer::PopPendingMessage (guint referee_ref)
  {
    gchar *frame = nullptr;

    g_mutex_lock (&_mailbox_mutex);
    if (_mailbox)
    {
      GQueue *queue = (GQueue *) g_hash_table_lookup (_mailbox,
                                                      GUINT_TO_POINTER (referee_ref));
      if (queue)
      {
        frame = (gchar *) g_queue_pop_head (queue);
      }
    }
    g_mutex_unlock (&_mailbox_mutex);

    return frame;
  }

  // --------------------------------------------------------------------------------
  gboolean WebAppServer::HasPendingMessage (guint referee_ref)
  {
    gboolean pending = FALSE;

    g_mutex_lock (&_mailbox_mutex);
    if (_mailbox)
    {
      GQueue *queue = (GQueue *) g_hash_table_lookup (_mailbox,
                                                      GUINT_TO_POINTER (referee_ref));
      pending = (queue && (g_queue_get_length (queue) > 0));
    }
    g_mutex_unlock (&_mailbox_mutex);

    return pending;
  }

  // --------------------------------------------------------------------------------
  // A frame is "<referee ref>" (registration) or "<referee ref>\n<iv>\n<cypher>" (message)
  void WebAppServer::OnFrame (Client *client,
                              gchar  *text)
  {
    gchar **lines = g_strsplit (text, "\n", 3);

    if (lines[0])
    {
      guint referee_ref = (guint) g_ascii_strtoull (lines[0], nullptr, 10);

      if (referee_ref)
      {
        client->_referee_ref = referee_ref;

        if (lines[1] && lines[2])
        {
          IncomingMessage *incoming = g_new (IncomingMessage, 1);

          incoming->_server       = this;
          incoming->_referee_ref  = referee_ref;
          incoming->_iv           = g_strdup (lines[1]);
          incoming->_cypher       = g_strdup (lines[2]);

          g_idle_add ((GSourceFunc) OnIncomingMessage,
                      incoming);
        }

        if (HasPendingMessage (referee_ref))
        {
          lws_callback_on_writable (client->_wsi);
        }
      }
    }

    g_strfreev (lines);
  }

  // --------------------------------------------------------------------------------
  gboolean WebAppServer::OnIncomingMessage (IncomingMessage *incoming)
  {
    WebAppServer *server    = incoming->_server;
    gchar        *url       = g_strdup_printf ("/sender/%u", incoming->_referee_ref);
    const gchar  *key       = server->_message_listener->GetSecretKey (url);
    gchar        *decrypted = nullptr;

    if (key)
    {
      Cryptor *cryptor = new Cryptor ();

      decrypted = cryptor->Decrypt (incoming->_cypher,
                                    incoming->_iv,
                                    key);
      cryptor->Release ();

      if (decrypted && !g_str_has_prefix (decrypted, "[Header]"))
      {
        g_free (decrypted);
        decrypted = nullptr;
      }
    }

    if (decrypted)
    {
      Message *message = new Message ((const guint8 *) decrypted);

      if (message->IsValid ())
      {
        server->_message_listener->OnMessage (message);
      }
      else
      {
        g_warning ("WebAppServer::OnIncomingMessage");
      }

      message->Release ();
      g_free (decrypted);
    }
    else
    {
      // The key is not (yet) known here: it belongs to the Marshaller which
      // enlisted this referee. Behave like the Android application does with
      // its broadcast messages so that the Marshaller gets a chance to handle it.
      Message *relay = new Message ("SmartPoule::ScoreSheetCall");

      relay->Set ("sender", url);
      relay->Set ("IV",     incoming->_iv);
      relay->Set ("cypher", incoming->_cypher);

      Ring::_broker->Broadcast (relay);

      relay->Release ();
    }

    g_free (url);
    g_free (incoming->_iv);
    g_free (incoming->_cypher);
    g_free (incoming);

    return G_SOURCE_REMOVE;
  }

  // --------------------------------------------------------------------------------
  int WebAppServer::OnWebSocketEvent (struct lws                *wsi,
                                      enum lws_callback_reasons  reason,
                                      void                      *user,
                                      void                      *in,
                                      size_t                     len)
  {
    Client                     *client   = (Client *) user;
    const struct lws_protocols *protocol = lws_get_protocol (wsi);
    WebAppServer               *server   = protocol ? (WebAppServer *) protocol->user : _instance;

    if (server == nullptr)
    {
      return 0;
    }

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wswitch-enum"
    switch (reason)
    {
      case LWS_CALLBACK_ESTABLISHED:
      {
        client->_wsi         = wsi;
        client->_referee_ref = 0;
        client->_input       = nullptr;

        server->_clients = g_list_prepend (server->_clients,
                                           client);
      }
      break;

      case LWS_CALLBACK_CLOSED:
      {
        if (client->_input)
        {
          g_string_free (client->_input, TRUE);
          client->_input = nullptr;
        }

        server->_clients = g_list_remove (server->_clients,
                                          client);
      }
      break;

      case LWS_CALLBACK_RECEIVE:
      {
        if (client->_input == nullptr)
        {
          client->_input = g_string_new (nullptr);
        }

        g_string_append_len (client->_input,
                             (const gchar *) in,
                             len);

        if (client->_input->len > MAX_FRAME_SIZE)
        {
          return -1;
        }

        if (lws_is_final_fragment (wsi) && (lws_remaining_packet_payload (wsi) == 0))
        {
          gchar *text = g_string_free (client->_input, FALSE);

          client->_input = nullptr;
          server->OnFrame (client, text);
          g_free (text);
        }
      }
      break;

      case LWS_CALLBACK_EVENT_WAIT_CANCELLED:
      {
        for (GList *c = server->_clients; c; c = g_list_next (c))
        {
          Client *current = (Client *) c->data;

          if (current->_referee_ref && HasPendingMessage (current->_referee_ref))
          {
            lws_callback_on_writable (current->_wsi);
          }
        }
      }
      break;

      case LWS_CALLBACK_SERVER_WRITEABLE:
      {
        gchar *frame = client->_referee_ref ? PopPendingMessage (client->_referee_ref) : nullptr;

        if (frame)
        {
          GString *buffer = g_string_new (nullptr);

          g_string_set_size   (buffer, LWS_PRE);
          g_string_append_len (buffer, frame, strlen (frame));

          lws_write (wsi,
                     (unsigned char *) &buffer->str[LWS_PRE],
                     buffer->len - LWS_PRE,
                     LWS_WRITE_TEXT);

          g_string_free (buffer, TRUE);
          g_free (frame);

          if (HasPendingMessage (client->_referee_ref))
          {
            lws_callback_on_writable (wsi);
          }
        }
      }
      break;

      default:
      break;
    }
#pragma GCC diagnostic pop

    return 0;
  }
}
