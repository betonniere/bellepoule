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

#include <glib.h>

namespace Net
{
  // Self-signed certificate used by the HTTPS server of the web referees
  class Certificate
  {
    public:
      // Returns the PEM file paths (to be freed), creating them if needed.
      // The certificate is kept between runs so that browsers remember the user's exception.
      static gboolean Ensure (const gchar  *ip_address,
                              gchar       **cert_path,
                              gchar       **key_path);

    private:
      static gboolean Create (const gchar  *ip_address,
                              gchar       **cert_pem,
                              gchar       **key_pem);
  };
}
