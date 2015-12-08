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

#include "util/object.hpp"

#include "pool_data.hpp"
#include "criteria_value.hpp"

#include "pool_fencer.hpp"

namespace NeoSwapper
{
  // --------------------------------------------------------------------------------
  Fencer::Fencer (Player   *player,
                  guint     rank,
                  PoolData *original_pool,
                  guint     criteria_count)
    : Object ("SmartSwapper::Fencer")
  {
    _new_pool      = NULL;
    _player        = player;
    _rank          = rank;
    _original_pool = original_pool;
    _criterias     = g_new0 (CriteriaValue *, criteria_count);
  }

  // --------------------------------------------------------------------------------
  Fencer::~Fencer ()
  {
    g_free (_criterias);
  }

  // --------------------------------------------------------------------------------
  gboolean Fencer::HasQuark (guint  at_depth,
                             GQuark quark)
  {
    return _criterias[at_depth]->HasQuark (quark);
  }

  // --------------------------------------------------------------------------------
  void Fencer::SetCriteria (guint          at_depth,
                            CriteriaValue *criteria)
  {
    _criterias[at_depth] = criteria;
  }

  // --------------------------------------------------------------------------------
  CriteriaValue *Fencer::GetCriteria (guint at_depth)
  {
    return _criterias[at_depth];
  }

  // --------------------------------------------------------------------------------
  gint Fencer::CompareRank (Fencer *a,
                            Fencer *b)
  {
    return a->_rank - b->_rank;
  }
}
