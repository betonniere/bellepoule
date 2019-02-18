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

#ifndef greg_upload_hpp
#define greg_upload_hpp

#include "uploader.hpp"

namespace Net
{
  class GregUploader : public Uploader
  {
    public:
      GregUploader (const gchar *url);

      void SetTeamEvent    (gboolean     is_team_event);
      void SetRunningState (gboolean     is_over);
      void SetDate         (guint        day, guint month, guint year);
      void SetLocation     (const gchar *location, const gchar *label);
      void SetLevel        (const gchar *level);
      void SetDivision     (const gchar *division);
      void SetWeapon       (guint        weapon);
      void SetGender       (guint        gender);
      void SetCategory     (const gchar *category);

    private:
      gboolean              _has_location;
      GData                *_form_fields;
      struct curl_httppost *_form_head;
      struct curl_httppost *_form_tail;
      gchar                *_local_file;
      gchar                *_remote_file;

      virtual ~GregUploader ();

      void PrepareJob (guint  job,
                       CURL  *curl);

      void CloseJob (guint job);

      void UploadFile (const gchar *filename);

      static void FeedFormField (GQuark        quark,
                                 const gchar  *value,
                                 GregUploader *uploader);
  };
}
#endif

