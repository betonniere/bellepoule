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

#include <string.h>

#include "uploader.hpp"

namespace Net
{
  // --------------------------------------------------------------------------------
  Uploader::Uploader (const gchar  *url,
                      UploadStatus  status_cbk,
                      Object       *status_object,
                      const gchar  *user,
                      const gchar  *passwd)
    : Object ("Uploader")
  {
    _job_count = 1;
    _header    = NULL;

    _url    = g_strdup (url);
    _user   = g_strdup (user);
    _passwd = g_strdup (passwd);

    _status_cbk        = status_cbk;
    _status_cbk_object = status_object;

    if (_status_cbk_object)
    {
      _status_cbk_object->Retain ();
    }

    _full_url = NULL;
    _iv       = NULL;
    _data     = NULL;
  }

  // --------------------------------------------------------------------------------
  Uploader::~Uploader ()
  {
    g_free (_url);
    g_free (_full_url);
    g_free (_iv);
    g_free (_user);
    g_free (_passwd);
    g_free (_data);

    Object::TryToRelease (_status_cbk_object);
  }

  // --------------------------------------------------------------------------------
  const gchar *Uploader::GetUrl ()
  {
    return _url;
  }

  // --------------------------------------------------------------------------------
  void Uploader::UploadFile (const gchar *filename,
                             const gchar *remote_file,
                             const gchar *remote_dir)
  {
    if (filename && _url && *_url)
    {
      gchar *basename = g_path_get_basename (filename);

      if (remote_dir == NULL)
      {
        _full_url = g_strdup_printf ("%s/%s", _url, basename);
      }
      else
      {
        _full_url = g_strdup_printf ("%s/%s/%s", _url, remote_dir, basename);
      }

      g_free (basename);
    }

    if (filename)
    {
      GError *error = NULL;

      if (g_file_get_contents (filename,
                               &_data,
                               &_data_length,
                               &error) == FALSE)
      {
        g_print ("Unable to read file: %s\n", error->message);
        g_error_free (error);
      }
    }

    Start ();
  }

  // --------------------------------------------------------------------------------
  void Uploader::UploadString (const gchar *string,
                               guchar      *iv)
  {
    _full_url = g_strdup (_url);

    g_free (_iv);
    _iv = g_base64_encode (iv, 16);

    _data        = g_strdup (string);
    _data_length = strlen (_data);

    Start ();
  }

  // --------------------------------------------------------------------------------
  void Uploader::Start ()
  {
    if (_data && _full_url)
    {
      GError *error = NULL;

      Retain ();

      if (!g_thread_create ((GThreadFunc) Looper,
                            this,
                            FALSE,
                            &error))
      {
        g_printerr ("Failed to create Uploader thread: %s\n", error->message);
        g_error_free (error);
        Release ();
      }
    }
  }

  // --------------------------------------------------------------------------------
  int Uploader::OnUpLoadTrace (CURL          *handle,
                               curl_infotype  type,
                               char          *data,
                               size_t         size,
                               Uploader      *uploader)
  {
    if (type == CURLINFO_TEXT)
    {
      g_print (BLUE "[Uploader] " ESC);
    }
    else if (type == CURLINFO_HEADER_IN)
    {
      g_print (GREEN "--CURLINFO_HEADER_IN------\n" ESC);
    }
    else if (type == CURLINFO_HEADER_OUT)
    {
      g_print (GREEN "--CURLINFO_HEADER_OUT-----\n" ESC);
    }
    else if (type == CURLINFO_DATA_IN)
    {
      g_print (GREEN "--CURLINFO_DATA_IN--------\n" ESC);
    }
    else if (type == CURLINFO_DATA_OUT)
    {
      g_print (GREEN "--CURLINFO_DATA_OUT-------\n" ESC);
      g_print ("......\n");
      return 0;
    }

    if (data && size)
    {
      gchar *printable_buffer = g_strndup (data, size);

      g_print ("%s", printable_buffer);
      if (printable_buffer[size-1] != '\n')
      {
        g_print ("\n");
      }
      g_free (printable_buffer);
    }

    return 0;
  }

  // --------------------------------------------------------------------------------
  size_t Uploader::ReadCallback (void     *ptr,
                                 size_t    size,
                                 size_t    nmemb,
                                 Uploader *uploader)
  {
    guint remaining_bytes = uploader->_data_length - uploader->_bytes_uploaded;
    guint bytes_to_copy   = MIN ((size*nmemb), remaining_bytes);

    memcpy (ptr,
            uploader->_data + uploader->_bytes_uploaded,
            bytes_to_copy);

    uploader->_bytes_uploaded += bytes_to_copy;

    return bytes_to_copy;
  }

  // --------------------------------------------------------------------------------
  gboolean Uploader::DeferedStatus (Uploader *uploader)
  {
    uploader->_status_cbk (uploader->_peer_status,
                           uploader->_status_cbk_object);
    uploader->Release ();

    return FALSE;
  }

  // --------------------------------------------------------------------------------
  void Uploader::PrepareJob (guint  job,
                             CURL  *curl)
  {
    _header = NULL;

    if (_iv)
    {
      gchar *iv_header = g_strdup_printf ("IV: %s", _iv);

      _header = curl_slist_append (NULL, iv_header);
      g_free (iv_header);

      curl_easy_setopt (curl, CURLOPT_HTTPHEADER, _header);
    }

    curl_easy_setopt (curl, CURLOPT_READFUNCTION,            ReadCallback);
    curl_easy_setopt (curl, CURLOPT_READDATA,                this);
    curl_easy_setopt (curl, CURLOPT_UPLOAD,                  1L);
    curl_easy_setopt (curl, CURLOPT_INFILESIZE_LARGE,        (curl_off_t) _data_length);
    curl_easy_setopt (curl, CURLOPT_URL,                     _full_url);
    //curl_easy_setopt (curl, CURLOPT_FTP_CREATE_MISSING_DIRS, CURLFTP_CREATE_DIR_RETRY);
#ifdef DEBUG
    curl_easy_setopt (curl, CURLOPT_DEBUGFUNCTION, OnUpLoadTrace);
    curl_easy_setopt (curl, CURLOPT_DEBUGDATA,     this);
    curl_easy_setopt (curl, CURLOPT_VERBOSE,       1L);
#endif

    if (_user && *_user && _passwd && *_passwd)
    {
      gchar *opt = g_strdup_printf ("%s:%s", _user, _passwd);

      curl_easy_setopt (curl, CURLOPT_USERPWD, opt);
      g_free (opt);
    }
  }

  // --------------------------------------------------------------------------------
  void Uploader::CloseJob (guint job)
  {
    curl_slist_free_all (_header);
  }

  // --------------------------------------------------------------------------------
  gpointer Uploader::Looper (Uploader *uploader)
  {
    gboolean defered_operation = FALSE;

    for (guint j = 0; j < uploader->_job_count; j++)
    {
      CURL *curl = curl_easy_init ();

      if (curl)
      {
        uploader->PrepareJob (j,
                              curl);

        uploader->_bytes_uploaded = 0;

        {
          CURLcode curl_code;

          curl_code = curl_easy_perform (curl);
          if (curl_code != CURLE_OK)
          {
            uploader->_peer_status = CONN_ERROR;
            g_print (RED "[Uploader Error] " ESC "%s\n", curl_easy_strerror (curl_code));
          }
          else
          {
            uploader->_peer_status = CONN_OK;
            g_print (YELLOW "[Uploader] " ESC "Done");
          }

          if (uploader->_status_cbk && uploader->_status_cbk_object)
          {
            defered_operation = TRUE;
            g_idle_add ((GSourceFunc) DeferedStatus,
                        uploader);
          }
        }

        uploader->CloseJob (j);
        curl_easy_cleanup (curl);
      }
    }

    if (defered_operation == FALSE)
    {
      uploader->Release ();
    }

    return NULL;
  }
}
