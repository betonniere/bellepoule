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
    _moved = 0;

    {
      _criteria_count = g_slist_length (criteria_list);
      _distributions  = g_new (GHashTable *, _criteria_count);
      for (guint i = 0; i < _criteria_count; i++)
      {
        _distributions[i] = g_hash_table_new_full (NULL,
                                                   NULL,
                                                   NULL,
                                                   (GDestroyNotify) Object::TryToRelease);
      }
    }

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

#ifdef DEBUG_SWAPPING
    for (guint i = 0; i < _criteria_count; i++)
    {
      g_hash_table_foreach (_distributions[i],
                            (GHFunc) Criteria::Dump,
                            NULL);
      PRINT (" ");
    }
#endif

    // Error processing
    for (_deep = 1; _deep <= _criteria_count; _deep++)
    {
      guint remaining_errors = 0;

      FindErrors ();

      while (_error_list && (g_list_length (_error_list) != remaining_errors))
      {
        remaining_errors = g_list_length (_error_list);
        DispatchErrors ();
      }
    }

    // Remove errors that have been silently fixed
    {
      GList *remaining = NULL;
      GList *current   = _error_list;

      while (current)
      {
        FencerProxy *error = (FencerProxy *) current->data;

        if (error->_original_pool == error->_new_pool)
        {
          remaining = g_list_prepend (remaining,
                                      error);
        }

        current = g_list_next (current);
      }

      g_list_free (_error_list);
      _error_list = remaining;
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
      PoolProxy *pool_proxy = _pool_table[i];
      GList     *current    = pool_proxy->_fencer_list;

      while (current)
      {
        FencerProxy *fencer = (FencerProxy *) current->data;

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
        pool_proxy->_pool->AddFencer (fencer->_player,
                                      _owner);

        current = g_list_next (current);
      }
    }
  }

  // --------------------------------------------------------------------------------
  void Swapper::CreatePoolTable (GSList *zones)
  {
    _pool_table = g_new (PoolProxy *, _nb_pools);

    for (guint i = 0; i < _nb_pools; i++)
    {
      Pool::PoolZone *zone = (Pool::PoolZone *) zones->data;

      _pool_table[i] = new PoolProxy (zone->GetPool (),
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
  void Swapper::ManageFencer (Player    *player,
                              PoolProxy *pool_proxy,
                              GSList    *criteria_list)
  {
    Player::AttributeId stage_start_rank_attr_id ("stage_start_rank", _owner);
    Attribute *stage_start_rank = player->GetAttribute (&stage_start_rank_attr_id);

    if (stage_start_rank == NULL)
    {
      g_print (RED "===>> E R R O R\n" ESC);
    }
    else
    {
      FencerProxy *fencer = new FencerProxy (player,
                                             stage_start_rank->GetUIntValue (),
                                             pool_proxy,
                                             _criteria_count);

      _fencer_list = g_list_append (_fencer_list,
                                    fencer);

      player->RemoveData (_owner,
                          "swapped_from");
      player->SetData (_owner,
                       "no_swapping_pool",
                       (void *) pool_proxy->_id);

      for (guint i = 0; i < _criteria_count; i++)
      {
        AttributeDesc       *attr_desc   = (AttributeDesc *) criteria_list->data;
        Player::AttributeId *criteria_id = new Player::AttributeId (attr_desc->_code_name);

        InsertCriteria (fencer,
                        _distributions[i],
                        criteria_id,
                        i);

        criteria_id->Release ();

        criteria_list = g_slist_next (criteria_list);
      }

      fencer->_original_pool->AddFencer (fencer);
    }
  }

  // --------------------------------------------------------------------------------
  void Swapper::InsertCriteria (FencerProxy         *fencer,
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
          Criteria *criteria;

          if (g_hash_table_lookup_extended (criteria_distribution,
                                            (gconstpointer) quark,
                                            NULL,
                                            (gpointer *) &criteria) == FALSE)
          {
            criteria = new Criteria (quark,
                                     _nb_pools,
                                     depth,
                                     _owner);
            g_hash_table_insert (criteria_distribution,
                                 (gpointer) quark,
                                 criteria);
          }

          fencer->SetCriteria(depth,
                              criteria);
          criteria->Use (fencer);
        }

        g_free (user_image);
      }
    }
  }

  // --------------------------------------------------------------------------------
  void Swapper::FindErrors ()
  {
    PRINT (GREEN "\n\nFind ERRORS" ESC);

    for (guint i = 0; i < _deep; i++)
    {
      GHashTableIter  iter;
      gpointer        key;
      Criteria       *criteria;

      g_hash_table_iter_init (&iter,
                              _distributions[i]);

      while (g_hash_table_iter_next (&iter,
                                     &key,
                                     (void **) &criteria))
      {
        PRINT (CYAN "%s" ESC, g_quark_to_string (GPOINTER_TO_UINT (key)));
        _error_list = criteria->GetErrors (_error_list);
      }
    }

    _error_list = g_list_sort (_error_list,
                               (GCompareFunc) FencerProxy::CompareRank);
  }

  // --------------------------------------------------------------------------------
  void Swapper::DispatchErrors ()
  {
    GList *remaining;

    PRINT (GREEN "\n\nDispatch ERRORS" ESC);

    remaining = DispatchFencers (_error_list);
    g_list_free (_error_list);
    _error_list = remaining;

#ifdef DEBUG_SWAPPING
    {
      GList *current = _error_list;

      PRINT ("\n");
      while (current)
      {
        FencerProxy *fencer = (FencerProxy *) current->data;

        PRINT ("<<  %s >>", fencer->_player->GetName ());
        current = g_list_next (current);
      }
    }
#endif
  }

  // --------------------------------------------------------------------------------
  GList *Swapper::DispatchFencers (GList *list)
  {
    GList       *remaining = g_list_copy (list);
    ListCrawler *crawler   = new ListCrawler (_fencer_list);

    while (list)
    {
      FencerProxy *error      = (FencerProxy *) list->data;
      PoolProxy   *error_pool = error->_new_pool;
      GList       *next;

      PRINT ("  %s", error->_player->GetName ());
      error_pool->RemoveFencer (error);

      crawler->Reset (error->_rank-1);
      next = crawler->GetNext ();
      while (next)
      {
        FencerProxy *x_fencer = (FencerProxy *) next->data;
        PoolProxy   *x_pool   = x_fencer->_new_pool;

        if (   (error_pool != x_pool)
            && (x_fencer->_rank != x_pool->_id)) // Prevent pool leader from being moved
        {
          x_pool->RemoveFencer (x_fencer);

          if (FencerCanGoTo (error,
                             x_pool,
                             _deep-1))
          {
            if (FencerCanGoTo (x_fencer,
                               error_pool,
                               _deep-1))
            {
              //PRINT (GREEN "     %s" ESC, x_fencer->_player->GetName ());
              error_pool->InsertFencer (x_fencer);
              x_pool->InsertFencer     (error);

              {
                GList *fixed = g_list_find (remaining,
                                            error);

                remaining = g_list_remove_link (remaining,
                                                fixed);
              }

              error = NULL;

              break;
            }
            PRINT (RED "     %s" ESC, x_fencer->_player->GetName ());
          }
          else
          {
            PRINT (RED "   %s" ESC, x_fencer->_player->GetName ());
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
  gboolean Swapper::FencerCanGoTo (FencerProxy *fencer,
                                   PoolProxy   *pool_proxy,
                                   guint        depth)
  {
    if (depth != 0)
    {
      if (FencerCanGoTo (fencer,
                         pool_proxy,
                         depth-1) == FALSE)
      {
        return FALSE;
      }
    }

    {
      Criteria *criteria = fencer->GetCriteria (depth);

      return criteria->FreePlaceIn (pool_proxy);
    }

    return FALSE;
  }

  // --------------------------------------------------------------------------------
  void Swapper::DumpPools ()
  {
#ifdef DEBUG_SWAPPING
    PRINT (" ");
    for (guint i = 0; i < _nb_pools; i++)
    {
      PoolProxy *pool_proxy = _pool_table[i];
      GList     *current    = pool_proxy->_fencer_list;

      PRINT ("--- Pool #%d", i+1);
      while (current)
      {
        FencerProxy *fencer = (FencerProxy *) current->data;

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
