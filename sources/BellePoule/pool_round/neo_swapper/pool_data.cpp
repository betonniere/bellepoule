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

#include "pool_fencer.hpp"
#include "pool_data.hpp"

namespace NeoSwapper
{
  // --------------------------------------------------------------------------------
  PoolData::PoolData (Pool::Pool    *pool,
                      guint          id,
                      guint          criteria_count)
    : Object ("SmartSwapper::PoolData")
  {
    _pool           = pool;
    _id             = id;
    _criteria_count = criteria_count;

    {
      _fencer_list = NULL;
      _size        = 0;
    }

    {
      _criteria_scores = g_new (GHashTable *, criteria_count);

      for (guint i = 0; i < criteria_count; i++)
      {
        _criteria_scores[i] = g_hash_table_new (NULL, NULL);
      }
    }
  }

  // --------------------------------------------------------------------------------
  PoolData::~PoolData ()
  {
    {
      g_list_foreach (_fencer_list,
                      (GFunc) Object::TryToRelease,
                      NULL);
      g_list_free (_fencer_list);
    }

    {
      for (guint i = 0; i < _criteria_count; i++)
      {
        g_hash_table_destroy (_criteria_scores[i]);
      }

      g_free (_criteria_scores);
    }
  }

  // --------------------------------------------------------------------------------
  void PoolData::AddFencer (Fencer *fencer)
  {
    fencer->_new_pool = this;

    _fencer_list = g_list_append (_fencer_list,
                                  fencer);

    _size++;

    for (guint i = 0; i < _criteria_count; i++)
    {
      ChangeCriteriaScore (fencer->_criteria_quarks[i],
                           _criteria_scores[i],
                           1);
    }
  }

  // --------------------------------------------------------------------------------
  void PoolData::InsertFencer (Fencer *fencer)
  {
    AddFencer (fencer);

    {
      Player::AttributeId attr_id ("stage_start_rank", _pool->GetDataOwner ());

      _fencer_list = g_list_sort_with_data (_fencer_list,
                                            (GCompareDataFunc) Fencer::CompareRank,
                                            &attr_id);
    }
  }

  // --------------------------------------------------------------------------------
  void PoolData::RemoveFencer (Fencer *fencer)
  {
    fencer->_new_pool = NULL;

    _fencer_list = g_list_remove (_fencer_list,
                                  fencer);
    _size--;

    for (guint i = 0; i < _criteria_count; i++)
    {
      ChangeCriteriaScore (fencer->_criteria_quarks[i],
                           _criteria_scores[i],
                           -1);
    }
  }

  // --------------------------------------------------------------------------------
  guint PoolData::GetScore (guint  criteria_depth,
                            GQuark criteria_quark)
  {
    return GPOINTER_TO_UINT (g_hash_table_lookup (_criteria_scores[criteria_depth],
                                                  GUINT_TO_POINTER (criteria_quark)));
  }

  // --------------------------------------------------------------------------------
  GList *PoolData::GetFencers (guint  from,
                               guint  criteria_depth,
                               GQuark criteria_quark)
  {
    GList *errors  = NULL;
    guint  found   = 0;
    GList *current = _fencer_list;

    while (current)
    {
      Fencer *fencer = (Fencer *) current->data;

      if (fencer->_criteria_quarks[criteria_depth] == criteria_quark)
      {
        if (found >= from)
        {
          printf (RED "  %02d  %s\n", _id, fencer->_player->GetName ());
          errors = g_list_prepend (errors,
                                   fencer);
        }
        found++;
      }

      current = g_list_next (current);
    }

    return errors;
  }

  // --------------------------------------------------------------------------------
  Fencer *PoolData::GetFencer (guint  at,
                               guint  criteria_depth,
                               GQuark criteria_quark)
  {
    guint  found   = 0;
    GList *current = _fencer_list;

    while (current)
    {
      Fencer *fencer = (Fencer *) current->data;

      if (fencer->_criteria_quarks[criteria_depth] == criteria_quark)
      {
        found++;
        if (found >= at)
        {
          return fencer;
        }
      }

      current = g_list_next (current);
    }

    return NULL;
  }

  // --------------------------------------------------------------------------------
  guint PoolData::GetTeammateRank (Fencer *fencer,
                                   guint   criteria_depth)
  {
    guint  rank    = 1;
    GList *current = _fencer_list;

    while (current)
    {
      Fencer *teammate = (Fencer *) current->data;

      if (teammate == fencer)
      {
        return rank;
      }

      if (teammate->_criteria_quarks[criteria_depth] == fencer->_criteria_quarks[criteria_depth])
      {
        if (fencer->_rank < teammate->_rank)
        {
          return rank;
        }

        rank++;
      }

      current = g_list_next (current);
    }

    return rank;
  }

  // --------------------------------------------------------------------------------
  void PoolData::ChangeCriteriaScore (GQuark      criteria,
                                      GHashTable *criteria_score,
                                      gint        delta_score)
  {
    guint score = GPOINTER_TO_UINT (g_hash_table_lookup (criteria_score,
                                                         (const void *) criteria));
    score += delta_score;

    g_hash_table_insert (criteria_score,
                         (void *) criteria,
                         (void *) score);
  }
}
