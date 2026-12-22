// Caractérisation du tri des arbitres de Hall::CompareReferee.
// CompareReferee est privée : on ouvre l'accès uniquement pour ce test.

#include <gtk/gtk.h>
#include <glib.h>
#include <string>
#include <vector>

#define private public
#include "hall.hpp"
#undef private

#include "util/player.hpp"
#include "affinities.hpp"
#include "slot.hpp"
#include "enlisted_referee.hpp"

#include "harness.hpp"

using namespace Marshaller;

namespace
{
  const GTimeSpan MIN = G_TIME_SPAN_MINUTE;

  void SetupTitles ()
  {
    static bool done = false;

    if (done == false)
    {
      // Même ordre de déclaration que Marshaller::Marshaller
      Affinities::Manage ("league", "blue");
      Affinities::Manage ("club",   "red");
      done = true;
    }
  }

  EnlistedReferee *MakePlayer (const gchar *club,
                               const gchar *league)
  {
    EnlistedReferee     *player = new EnlistedReferee ();
    Player::AttributeId  club_id   ("club");
    Player::AttributeId  league_id ("league");

    player->SetAttributeValue (&club_id,   club);
    player->SetAttributeValue (&league_id, league);

    player->SetData (nullptr,
                     "affinities",
                     new Affinities (player),
                     (GDestroyNotify) Affinities::Destroy);
    return player;
  }

  gint Compare (EnlistedReferee *a, EnlistedReferee *b, EnlistedReferee *fencer)
  {
    GList *fencers = g_list_append (nullptr, fencer);
    gint   result  = Hall::CompareReferee (a, b, fencers);

    g_list_free (fencers);
    return result;
  }
}

TEST (referee_without_link_is_preferred)
{
  SetupTitles ();

  EnlistedReferee *fencer = MakePlayer ("PARIS", "IDF");
  EnlistedReferee *linked = MakePlayer ("PARIS", "OTHER");
  EnlistedReferee *clean  = MakePlayer ("LYON",  "RA");

  CHECK (Compare (linked, clean, fencer) > 0);
  CHECK (Compare (clean, linked, fencer) < 0);
  CHECK (Compare (clean, clean,  fencer) == 0);

  fencer->Release ();
  linked->Release ();
  clean->Release ();
}

TEST (equal_links_fall_back_to_workload)
{
  SetupTitles ();

  EnlistedReferee *fencer = MakePlayer ("PARIS", "IDF");
  EnlistedReferee *busy   = MakePlayer ("LYON",  "RA");
  EnlistedReferee *idle   = MakePlayer ("NICE",  "PACA");

  GDateTime *start = g_date_time_new_utc (2024, 1, 1, 9, 0, 0);
  Slot      *slot  = new Slot (nullptr, start, nullptr, 30 * MIN);

  busy->AddSlot (slot);

  CHECK (Compare (busy, idle, fencer) > 0);
  CHECK (Compare (idle, busy, fencer) < 0);

  g_date_time_unref (start);
  slot->Release ();
  fencer->Release ();
  busy->Release ();
  idle->Release ();
}

// Les titres sont comparés dans l'ordre de leur déclaration : un lien de club
// l'emporte toujours sur n'importe quel nombre de liens de ligue.
TEST (first_declared_title_dominates)
{
  SetupTitles ();

  EnlistedReferee *fencer_a = MakePlayer ("PARIS", "IDF");
  EnlistedReferee *fencer_b = MakePlayer ("LYON",  "IDF");
  EnlistedReferee *fencer_c = MakePlayer ("NICE",  "IDF");
  EnlistedReferee *club_link   = MakePlayer ("PARIS", "RA");    // 1 lien de club
  EnlistedReferee *league_link = MakePlayer ("BREST", "IDF");   // 3 liens de ligue

  GList *fencers = g_list_append (g_list_append (g_list_append (nullptr, fencer_a), fencer_b), fencer_c);

  CHECK (Hall::CompareReferee (club_link, league_link, fencers) > 0);
  CHECK (Hall::CompareReferee (league_link, club_link, fencers) < 0);

  g_list_free (fencers);
  fencer_a->Release ();
  fencer_b->Release ();
  fencer_c->Release ();
  club_link->Release ();
  league_link->Release ();
}
