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
#include <glib/gstdio.h>
#include <sys/stat.h>

#ifdef G_OS_WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#endif

#include "util/global.hpp"
#include "ring.hpp"

#include "web_server.hpp"

namespace Net
{
  // --------------------------------------------------------------------------------
  WebServer::WebServer (Listener *listener)
    : Object ("WebServer")
  {
    _listener = listener;
    _daemon   = nullptr;
  }

  // --------------------------------------------------------------------------------
  WebServer::~WebServer ()
  {
    Stop ();
  }

  // --------------------------------------------------------------------------------
  void WebServer::Start ()
  {
    Stop ();

    {
      struct sockaddr_in address;
      guint              port = 80;

      if (Global::_www_port[0] == ':')
      {
        port = (guint) g_ascii_strtoull (&Global::_www_port[1], nullptr, 10);
      }

      memset (&address, 0, sizeof (address));
      address.sin_family = AF_INET;
      address.sin_port   = htons (port);
      if (inet_pton (AF_INET, Ring::_broker->GetIpV4Address (), &address.sin_addr) != 1)
      {
        address.sin_addr.s_addr = htonl (INADDR_ANY);
      }

      _daemon = MHD_start_daemon (MHD_USE_SELECT_INTERNALLY,
                                  0,
                                  nullptr, nullptr,
                                  (MHD_AccessHandlerCallback) OnRequest, this,
                                  MHD_OPTION_SOCK_ADDR,       &address,
#ifdef G_OS_WIN32
                                  MHD_OPTION_LISTENING_ADDRESS_REUSE, 1,
#endif
                                  MHD_OPTION_END);
    }

    if (_daemon == nullptr)
    {
      g_warning ("WebServer::Start: unable to listen on %s%s",
                 Ring::_broker->GetIpV4Address (),
                 Global::_www_port);
    }

    _listener->OnWebServerState (FALSE,
                                 _daemon != nullptr);
  }

  // --------------------------------------------------------------------------------
  void WebServer::Stop ()
  {
    if (_daemon)
    {
      MHD_stop_daemon (_daemon);
      _daemon = nullptr;
    }
  }

  // --------------------------------------------------------------------------------
  const gchar *WebServer::GetMimeType (const gchar *path)
  {
    static const struct
    {
      const gchar *extension;
      const gchar *type;
    } types[] =
    {
      {".html",   "text/html; charset=utf-8"},
      {".js",     "text/javascript; charset=utf-8"},
      {".css",    "text/css; charset=utf-8"},
      {".json",   "application/json; charset=utf-8"},
      {".cotcot", "application/xml; charset=utf-8"},
      {".xml",    "application/xml; charset=utf-8"},
      {".svg",    "image/svg+xml"},
      {".png",    "image/png"},
      {".gif",    "image/gif"},
      {".jpg",    "image/jpeg"},
      {".ico",    "image/x-icon"}
    };

    for (guint i = 0; i < G_N_ELEMENTS (types); i++)
    {
      if (g_str_has_suffix (path, types[i].extension))
      {
        return types[i].type;
      }
    }

    return "application/octet-stream";
  }

  // --------------------------------------------------------------------------------
  gboolean WebServer::IsSafePath (const gchar *path)
  {
    if (strchr (path, '\\') || strstr (path, ".."))
    {
      return FALSE;
    }

    return TRUE;
  }

  // --------------------------------------------------------------------------------
  void WebServer::CollectCompetitions (const gchar *root,
                                       const gchar *relative,
                                       GString     *json,
                                       gboolean    *first)
  {
    gchar *dir_path = g_build_filename (root, relative, nullptr);
    GDir  *dir      = g_dir_open (dir_path, 0, nullptr);

    if (dir)
    {
      const gchar *name;

      while ((name = g_dir_read_name (dir)))
      {
        gchar       *child_relative = relative[0] ? g_strconcat (relative, "/", name, nullptr) : g_strdup (name);
        gchar       *child_path     = g_build_filename (root, child_relative, nullptr);
        GStatBuf     info;

        if (g_stat (child_path, &info) == 0)
        {
          if (g_file_test (child_path, G_FILE_TEST_IS_DIR))
          {
            CollectCompetitions (root, child_relative, json, first);
          }
          else if (g_str_has_suffix (name, ".cotcot"))
          {
            g_string_append_printf (json, "%s{\"file\":\"", *first ? "" : ",");
            for (const gchar *c = child_relative; *c; c++)
            {
              if (*c == '"' || *c == '\\')
              {
                g_string_append_c (json, '\\');
              }
              if ((guchar) *c >= 0x20)
              {
                g_string_append_c (json, *c);
              }
            }
            g_string_append_printf (json, "\",\"mtime\":%" G_GINT64_FORMAT "}", (gint64) info.st_mtime);
            *first = FALSE;
          }
        }

        g_free (child_path);
        g_free (child_relative);
      }

      g_dir_close (dir);
    }

    g_free (dir_path);
  }

  // --------------------------------------------------------------------------------
  int WebServer::Reply (struct MHD_Connection *connection,
                        guint                  status,
                        const gchar           *mime_type,
                        const gchar           *content,
                        gsize                  length)
  {
    struct MHD_Response *response = MHD_create_response_from_buffer (length,
                                                                     (void *) content,
                                                                     MHD_RESPMEM_MUST_COPY);
    int ret;

    MHD_add_response_header (response, "Content-Type",  mime_type);
    MHD_add_response_header (response, "Cache-Control", "no-store");
    ret = MHD_queue_response (connection, status, response);
    MHD_destroy_response (response);

    return ret;
  }

  // --------------------------------------------------------------------------------
  int WebServer::OnRequest (WebServer             *server,
                            struct MHD_Connection *connection,
                            const char            *url,
                            const char            *method,
                            const char            *version,
                            const char            *upload_data,
                            size_t                *upload_data_size,
                            void                 **context)
  {
    static const gchar not_found[] = "Not found";

    if (g_strcmp0 (method, "GET") != 0)
    {
      return Reply (connection, MHD_HTTP_METHOD_NOT_ALLOWED, "text/plain", "", 0);
    }

    if (IsSafePath (url) == FALSE)
    {
      return Reply (connection, MHD_HTTP_BAD_REQUEST, "text/plain", "Bad request", 11);
    }

    {
      static const gchar prefix[] = "/poulecast";

      if (g_strcmp0 (url, "/") == 0 || g_strcmp0 (url, prefix) == 0)
      {
        struct MHD_Response *response = MHD_create_response_from_buffer (0, (void *) "", MHD_RESPMEM_PERSISTENT);
        int                  ret;

        MHD_add_response_header (response, "Location", "/poulecast/");
        ret = MHD_queue_response (connection, MHD_HTTP_MOVED_PERMANENTLY, response);
        MHD_destroy_response (response);

        return ret;
      }

      if (g_str_has_prefix (url, "/poulecast/") == FALSE)
      {
        return Reply (connection, MHD_HTTP_NOT_FOUND, "text/plain", not_found, strlen (not_found));
      }

      url += strlen (prefix);
    }

    if (g_strcmp0 (url, "/api/competitions") == 0)
    {
      GString  *json  = g_string_new ("[");
      gboolean  first = TRUE;
      int       ret;

      CollectCompetitions (Global::_www, "", json, &first);
      g_string_append_c (json, ']');

      ret = Reply (connection, MHD_HTTP_OK, "application/json", json->str, json->len);
      g_string_free (json, TRUE);

      return ret;
    }

    {
      gchar *path;
      gchar *content = nullptr;
      gsize  length  = 0;
      int    ret;

      if (g_strcmp0 (url, "/") == 0)
      {
        url = "/index.html";
      }

      if (g_str_has_prefix (url, "/cotcot/"))
      {
        path = g_build_filename (Global::_www, &url[strlen ("/cotcot/")], nullptr);
      }
      else
      {
        path = g_build_filename (Global::_www_static, "poulecast", &url[1], nullptr);
      }

      if (g_file_test (path, G_FILE_TEST_IS_REGULAR) && g_file_get_contents (path, &content, &length, nullptr))
      {
        ret = Reply (connection, MHD_HTTP_OK, GetMimeType (path), content, length);
      }
      else
      {
        ret = Reply (connection, MHD_HTTP_NOT_FOUND, "text/plain", not_found, strlen (not_found));
      }

      g_free (content);
      g_free (path);

      return ret;
    }
  }
}
