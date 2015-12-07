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

#ifndef neo_swapper_hpp
#define neo_swapper_hpp

#include "util/object.hpp"
#include "util/player.hpp"
#include "pool_round/swapper.hpp"

#include "criteria_value.hpp"
#include "pool_fencer.hpp"
#include "pool_data.hpp"
#include "list_crawler.hpp"

namespace NeoSwapper
{
  class Swapper : public Object, public Pool::Swapper
  {
    public:
      static Pool::Swapper *Create (Object *owner);

      void Delete ();

      void Init (GSList *zones,
                 guint   fencer_count);

      void Swap (GSList *criteria_list,
                 GSList *fencer_list);

      guint HasErrors ();

      guint GetMoved ();

    private:
      Swapper (Object *rank_attr_id);

      virtual ~Swapper ();

      void Clean ();

      void StoreSwapping ();

      void DumpPools ();

    private:
      void CreatePoolTable (GSList *zones);

      void DeletePoolTable ();

      void ManageFencer (Player   *player,
                         PoolData *pool_data,
                         GSList   *criteria_list);

    private:
      GHashTable *LookUpDistribution (GList               *fencer_list,
                                      Player::AttributeId *criteria_id,
                                      guint                depth);

      void InsertCriteria (Fencer              *fencer,
                           GHashTable          *criteria_distribution,
                           Player::AttributeId *criteria_id,
                           guint                depth);

    private:
      void FindErrors ();

      void DispatchErrors ();

      GList *DispatchFencers (GList *list);

      gboolean FencerCanGoTo (Fencer   *fencer,
                              PoolData *pool_data,
                              guint     depth);

    private:
      Object        *_owner;
      GSList        *_zones;
      GList         *_fencer_list;
      guint          _nb_pools;
      PoolData     **_pool_table;
      GHashTable   **_distributions;
      GList         *_error_list;
      guint          _moved;
      guint          _criteria_count;
  };
}

#endif
