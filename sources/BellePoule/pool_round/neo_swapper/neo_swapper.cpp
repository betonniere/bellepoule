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

#include "pool_round/pool.hpp"
#include "pool_round/pool_zone.hpp"

#include "neo_swapper.hpp"

namespace NeoSwapper
{
#ifdef DEBUG
#define DEBUG_SWAPPING
#endif

#ifdef DEBUG_SWAPPING
#define PRINT(...)\
  {\
    g_print (__VA_ARGS__);\
    g_print ("\n");\
  }
#else
#define PRINT(...)
#endif

  // --------------------------------------------------------------------------------
  Swapper::Swapper (Object *owner)
    : Object ("NeoSwapper")
  {
    _owner = owner;

    _error_list = NULL;
    _moved      = 0;

    _criteria_count = 0;
    _distributions  = NULL;

    _nb_pools    = 0;
    _pool_table  = NULL;
    _fencer_list = NULL;
  }

  // --------------------------------------------------------------------------------
  Swapper::~Swapper ()
  {
    Clean ();
  }

  // --------------------------------------------------------------------------------
  Pool::Swapper *Swapper::Create (Object *owner)
  {
    return new Swapper (owner);
  }

  // --------------------------------------------------------------------------------
  void Swapper::Clean ()
  {
    g_list_free (_error_list);
    _error_list = NULL;

    for (guint i = 0; i < _criteria_count; i++)
    {
      g_hash_table_destroy (_distributions[i]);
    }

    g_free (_distributions);
  }

  // --------------------------------------------------------------------------------
  void Swapper::Delete ()
  {
    Release ();
  }

  // --------------------------------------------------------------------------------
  void Swapper::Init (GSList *zones,
                      guint   fencer_count)
  {
    Clean ();

    _zones    = zones;
    _nb_pools = g_slist_length (zones);
  }

  // --------------------------------------------------------------------------------
  void Swapper::Swap (GSList *criteria_list,
                      GSList *fencer_list)
  {
    _moved          = 0;
    _criteria_count = g_slist_length (criteria_list);
    _distributions  = g_new (GHashTable *, _criteria_count);

    CreatePoolTable (_zones);

    // Default seeding
    {
      GSList *current = fencer_list;

      for (guint i = 0; current != NULL; i++)
      {
        guint pool_index;

        if (((i / _nb_pools) % 2) == 0)
        {
          pool_index = i % _nb_pools;
        }
        else
        {
          pool_index = _nb_pools-1 - i % _nb_pools;
        }

        ManageFencer ((Player *) current->data,
                      _pool_table[pool_index],
                      criteria_list);

        current = g_slist_next (current);
      }
    }

    // Look up distribution
    for (guint i = 0; i < _criteria_count; i++)
    {
      AttributeDesc       *attr_desc   = (AttributeDesc *) criteria_list->data;
      Player::AttributeId *criteria_id = new Player::AttributeId (attr_desc->_code_name);

      _distributions[i] = LookUpDistribution (_fencer_list,
                                              criteria_id,
                                              i);
      criteria_id->Release ();

      criteria_list = g_slist_next (criteria_list);
    }

    // Error processing
    {
      FindErrors ();
      DispatchErrors ();
    }

    StoreSwapping ();
    DeletePoolTable ();

    g_list_free (_fencer_list);
    _fencer_list = NULL;
  }

  // --------------------------------------------------------------------------------
  void Swapper::StoreSwapping ()
  {
    for (guint i = 0; i < _nb_pools; i++)
    {
      PoolData *pool_data = _pool_table[i];
      GList    *current   = pool_data->_fencer_list;

      while (current)
      {
        Fencer *fencer = (Fencer *) current->data;

        if (fencer->_player->GetIntData (_owner, "no_swapping_pool") != (gint) (i+1))
        {
          _moved++;

          fencer->_player->SetData (_owner,
                                    "swapped_from",
                                    (void *) fencer->_original_pool->_id);
        }

        fencer->_player->SetData (_owner,
                                  "original_pool",
                                  (void *) (i+1));
        pool_data->_pool->AddFencer (fencer->_player,
                                     _owner);

        current = g_list_next (current);
      }
    }
  }

  // --------------------------------------------------------------------------------
  void Swapper::CreatePoolTable (GSList *zones)
  {
    _pool_table = g_new (PoolData *, _nb_pools);

    for (guint i = 0; i < _nb_pools; i++)
    {
      Pool::PoolZone *zone = (Pool::PoolZone *) zones->data;

      _pool_table[i] = new PoolData (zone->GetPool (),
                                     i+1,
                                     _criteria_count);

      zones = g_slist_next (zones);
    }
  }

  // --------------------------------------------------------------------------------
  void Swapper::DeletePoolTable ()
  {
    for (guint i = 0; i < _nb_pools; i++)
    {
      _pool_table[i]->Release ();
    }

    g_free (_pool_table);
    _pool_table = NULL;
  }

  // --------------------------------------------------------------------------------
  void Swapper::ManageFencer (Player   *player,
                              PoolData *pool_data,
                              GSList   *criteria_list)
  {
    Player::AttributeId stage_start_rank_attr_id ("stage_start_rank", _owner);
    Attribute *stage_start_rank = player->GetAttribute (&stage_start_rank_attr_id);

    if (stage_start_rank == NULL)
    {
      g_print (RED "===>> E R R O R\n" ESC);
    }
    else
    {
      Fencer *fencer = new Fencer (player,
                                   stage_start_rank->GetUIntValue (),
                                   pool_data,
                                   _criteria_count);

      _fencer_list = g_list_append (_fencer_list,
                                    fencer);

      player->RemoveData (_owner,
                          "swapped_from");
      player->SetData (_owner,
                       "no_swapping_pool",
                       (void *) pool_data->_id);

      for (guint i = 0; i < _criteria_count; i++)
      {
        AttributeDesc       *attr_desc     = (AttributeDesc *) criteria_list->data;
        Player::AttributeId *criteria_id   = new Player::AttributeId (attr_desc->_code_name);
        Attribute           *criteria_attr = player->GetAttribute (criteria_id);

        if (criteria_attr)
        {
          gchar *user_image = criteria_attr->GetUserImage (AttributeDesc::LONG_TEXT);

          fencer->_criteria_quarks[i] = g_quark_from_string (user_image);
          g_free (user_image);
        }
        criteria_id->Release ();

        criteria_list = g_slist_next (criteria_list);
      }

      fencer->_original_pool->AddFencer (fencer);
    }
  }

  // --------------------------------------------------------------------------------
  GHashTable *Swapper::LookUpDistribution (GList               *fencer_list,
                                           Player::AttributeId *criteria_id,
                                           guint                depth)
  {
    GHashTable *criteria_distribution = g_hash_table_new_full (NULL,
                                                               NULL,
                                                               NULL,
                                                               (GDestroyNotify) Object::TryToRelease);

    while (fencer_list)
    {
      InsertCriteria ((Fencer *) fencer_list->data,
                      criteria_distribution,
                      criteria_id,
                      depth);

      fencer_list = g_list_next (fencer_list);
    }

#ifdef DEBUG_SWAPPING
    g_hash_table_foreach (criteria_distribution,
                          (GHFunc) CriteriaValue::Dump,
                          NULL);
    PRINT (" ");
#endif

    return criteria_distribution;
  }

  // --------------------------------------------------------------------------------
  void Swapper::InsertCriteria (Fencer              *fencer,
                                GHashTable          *criteria_distribution,
                                Player::AttributeId *criteria_id,
                                guint                depth)
  {
    if (criteria_id)
    {
      Player    *player        = fencer->_player;
      Attribute *criteria_attr = player->GetAttribute (criteria_id);

      if (criteria_attr)
      {
        gchar *user_image = criteria_attr->GetUserImage (AttributeDesc::LONG_TEXT);
        GQuark quark      = g_quark_from_string (user_image);

        {
          CriteriaValue *criteria_value;

          if (g_hash_table_lookup_extended (criteria_distribution,
                                            (gconstpointer) quark,
                                            NULL,
                                            (gpointer *) &criteria_value) == FALSE)
          {
            criteria_value = new CriteriaValue (quark,
                                                _nb_pools,
                                                depth,
                                                _owner);

            g_hash_table_insert (criteria_distribution,
                                 (gpointer) quark,
                                 criteria_value);
          }
          criteria_value->Use (fencer);
        }

        g_free (user_image);
      }
    }
  }

  // --------------------------------------------------------------------------------
  void Swapper::FindErrors ()
  {
    PRINT (GREEN "\n\nFind ERRORS" ESC);

    for (guint i = 0; i < _criteria_count; i++)
    {
      GHashTableIter  iter;
      gpointer        key;
      CriteriaValue  *criteria_value;

      g_hash_table_iter_init (&iter,
                              _distributions[i]);

      while (g_hash_table_iter_next (&iter,
                                     &key,
                                     (void **) &criteria_value))
      {
        printf (CYAN "%s\n" ESC, g_quark_to_string (GPOINTER_TO_UINT (key)));
        _error_list = criteria_value->GetErrors (_error_list);
      }
    }

    _error_list = g_list_sort (_error_list,
                               (GCompareFunc) Fencer::CompareRank);
  }

  // --------------------------------------------------------------------------------
  void Swapper::DispatchErrors ()
  {
    GList *remaining;

    PRINT (GREEN "\n\nDispatch ERRORS" ESC);

    remaining = DispatchFencers (_error_list);
    g_list_free (_error_list);
    _error_list = remaining;
  }

  // --------------------------------------------------------------------------------
  GList *Swapper::DispatchFencers (GList *list)
  {
    GList       *remaining = g_list_copy (list);
    ListCrawler *crawler   = new ListCrawler (_fencer_list);

    while (list)
    {
      Fencer   *error      = (Fencer *) list->data;
      PoolData *error_pool = error->_new_pool;
      GList    *next;

      PRINT ("  %s", error->_player->GetName ());
      error_pool->RemoveFencer (error);

      crawler->Reset (error->_rank-1);
      next = crawler->GetNext ();
      while (next)
      {
        Fencer   *x_fencer = (Fencer *) next->data;
        PoolData *x_pool   = x_fencer->_new_pool;

        if (error_pool != x_pool)
        {
          x_pool->RemoveFencer (x_fencer);

          PRINT ("     %s", x_fencer->_player->GetName ());
          if (FencerCanGoTo (x_fencer,
                             error_pool,
                             _criteria_count-1))
          {
            if (FencerCanGoTo (x_fencer,
                               error_pool,
                               _criteria_count-1))
            {
              error_pool->InsertFencer (x_fencer);
              x_pool->InsertFencer     (error);
              error = NULL;

              {
                GList *fixed = g_list_find (remaining,
                                            list->data);

                remaining = g_list_remove_link (remaining,
                                                fixed);
              }

              break;
            }
          }

          x_pool->InsertFencer (x_fencer);
        }
        next = crawler->GetNext ();
      }

      if (error)
      {
        error_pool->InsertFencer (error);
      }

      list = g_list_next (list);
    }

    crawler->Release ();

    return remaining;
  }

  // --------------------------------------------------------------------------------
  gboolean Swapper::FencerCanGoTo (Fencer   *fencer,
                                   PoolData *pool_data,
                                   guint     depth)
  {
    if (depth != 0)
    {
      if (FencerCanGoTo (fencer,
                         pool_data,
                         depth-1) == FALSE)
      {
        return FALSE;
      }
    }

    {
      CriteriaValue *criteria_value = (CriteriaValue *) g_hash_table_lookup (_distributions[depth],
                                                                             (const void *) fencer->_criteria_quarks[depth]);

      if (criteria_value)
      {
      }

      return FALSE;
    }
  }

  // --------------------------------------------------------------------------------
  void Swapper::DumpPools ()
  {
#ifdef DEBUG_SWAPPING
    PRINT (" ");
    for (guint i = 0; i < _nb_pools; i++)
    {
      PoolData *pool_data = _pool_table[i];
      GList    *current   = pool_data->_fencer_list;

      PRINT ("--- Pool #%d", i+1);
      while (current)
      {
        Fencer *fencer = (Fencer *) current->data;

        PRINT ("        %s", fencer->_player->GetName ());
        current = g_list_next (current);
      }
    }
    PRINT (" ");
#endif
  }

  // --------------------------------------------------------------------------------
  guint Swapper::HasErrors ()
  {
    return _error_list != NULL;
  }

  // --------------------------------------------------------------------------------
  guint Swapper::GetMoved ()
  {
    return _moved;
  }
}
