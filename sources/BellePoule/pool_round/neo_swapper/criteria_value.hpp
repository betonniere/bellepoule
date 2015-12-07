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

#ifndef criteria_hpp
#define criteria_hpp

#include "util/object.hpp"
#include "util/attribute.hpp"
#include "util/player.hpp"

#include "pool_fencer.hpp"

namespace NeoSwapper
{
  class CriteriaValue : public Object
  {
    public:
      CriteriaValue (GQuark  quark,
                     guint   pool_count,
                     guint   depth,
                     Object *owner);

      void Use (Fencer *fencer);

      GList *GetErrors (GList *errors);

      static void Dump (GQuark         quark,
                        CriteriaValue *criteria_value);

    private:
      Object *_owner;
      GQuark  _quark;
      guint   _depth;
      guint   _pool_count;
      GSList *_fencer_list;
      guint   _fencer_count;

      guint   _min_per_pool;
      guint   _over_populated_pool;

      ~CriteriaValue ();

      void UpdateProfile ();

      gboolean CanFloat (Fencer *fencer);
  };
}

#endif
