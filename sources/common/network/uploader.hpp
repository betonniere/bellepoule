// Copyright (C) 2011 Yannick Le Roux.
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

#ifndef upload_hpp
#define upload_hpp

#include <curl/curl.h>
#include <glib.h>
#include "util/object.hpp"

namespace Net
{
  class Uploader : public Object
  {
    public:
      typedef enum
      {
        CONN_OK,
        CONN_ERROR
      } PeerStatus;

      typedef void (*UploadStatus) (PeerStatus  peer_status,
                                    Object     *object);

      Uploader (const gchar  *url,
                UploadStatus  status_cbk,
                Object       *status_object,
                const gchar  *user,
                const gchar  *passwd);

      virtual void UploadFile (const gchar *filename,
                               const gchar *remote_file,
                               const gchar *remote_dir = NULL);

      void UploadString (const gchar *string,
                         guchar      *iv);

      const gchar *GetUrl ();

    protected:
      guint              _job_count;
      gchar             *_full_url;
      gchar             *_data;
      struct curl_slist *_header;

      virtual ~Uploader ();

      void Start ();

      virtual void PrepareJob (guint  job,
                               CURL  *curl);

      virtual void CloseJob (guint job);

      static int OnUpLoadTrace (CURL          *handle,
                                curl_infotype  type,
                                char          *data,
                                size_t         size,
                                Uploader      *uploader);

    private:
      gchar        *_user;
      gchar        *_passwd;
      gchar        *_iv;
      gchar        *_url;
      gsize         _data_length;
      guint         _bytes_uploaded;
      UploadStatus  _status_cbk;
      Object       *_status_cbk_object;
      PeerStatus    _peer_status;

      static gpointer Looper (Uploader *uploader);

      static size_t ReadCallback (void     *ptr,
                                  size_t    size,
                                  size_t    nmemb,
                                  Uploader *uploader);

      static gboolean DeferedStatus (Uploader *uploader);
  };

}
#endif

