// Caractérisation de EnlistedReferee (disponibilité, charge de travail).

#include <glib.h>

#include "util/object.hpp"
#include "util/player.hpp"
#include "util/attribute.hpp"
#include "slot.hpp"
#include "enlisted_referee.hpp"

#include "harness.hpp"

using namespace Marshaller;

namespace
{
  const GTimeSpan MIN = G_TIME_SPAN_MINUTE;

  GDateTime *At (int hour, int minute = 0)
  {
    return g_date_time_new_utc (2024, 1, 1, hour, minute, 0);
  }

  // Les arbitres sont toujours réservés sur des créneaux bornés (Slot::SetDuration
  // renseigne la fin lors de AddJob).
  Slot *MakeSlot (int hour, int minute, GTimeSpan duration)
  {
    GDateTime *start = At (hour, minute);
    GDateTime *end   = g_date_time_add (start, duration);
    Slot      *slot  = new Slot (nullptr, start, end, duration);

    g_date_time_unref (start);
    g_date_time_unref (end);
    return slot;
  }

  EnlistedReferee *MakeReferee (gboolean attending = TRUE)
  {
    EnlistedReferee     *referee = new EnlistedReferee ();
    Player::AttributeId  attending_attr_id ("attending");

    referee->SetAttributeValue (&attending_attr_id, (guint) attending);
    return referee;
  }

  // Un arbitre déjà engagé sur [9h00, 9h30[
  struct BusyReferee
  {
    BusyReferee ()
    {
      referee = MakeReferee ();
      booked  = MakeSlot (9, 0, 30 * MIN);
      referee->AddSlot (booked);
    }

    ~BusyReferee ()
    {
      referee->Release ();
      booked->Release ();
    }

    gboolean AvailableAt (int hour, int minute, GTimeSpan duration)
    {
      Slot     *wanted = MakeSlot (hour, minute, duration);
      gboolean  result = referee->IsAvailableFor (wanted, duration);

      wanted->Release ();
      return result;
    }

    EnlistedReferee *referee;
    Slot            *booked;
  };
}

TEST (referee_not_attending_is_never_available)
{
  EnlistedReferee *referee = MakeReferee (FALSE);
  Slot            *wanted  = MakeSlot (8, 0, 30 * MIN);

  CHECK (referee->IsAvailableFor (wanted, 30 * MIN) == FALSE);

  wanted->Release ();
  referee->Release ();
}

TEST (referee_without_booking_is_available)
{
  EnlistedReferee *referee = MakeReferee ();
  Slot            *wanted  = MakeSlot (8, 0, 30 * MIN);

  CHECK (referee->IsAvailableFor (wanted, 30 * MIN));

  wanted->Release ();
  referee->Release ();
}

TEST (referee_is_unavailable_when_overlapping_a_booking)
{
  BusyReferee busy;

  CHECK (busy.AvailableAt (9, 0,  30 * MIN) == FALSE);   // même créneau
  CHECK (busy.AvailableAt (9, 15, 30 * MIN) == FALSE);   // chevauche la fin
  CHECK (busy.AvailableAt (8, 45, 30 * MIN) == FALSE);   // chevauche le début
  CHECK (busy.AvailableAt (8, 0,  30 * MIN));            // avant
  CHECK (busy.AvailableAt (10, 0, 30 * MIN));            // après
}

// Aucun temps de repos n'est exigé entre deux matchs consécutifs.
TEST (referee_can_chain_back_to_back_without_rest)
{
  BusyReferee busy;

  CHECK (busy.AvailableAt (9, 30, 30 * MIN));
  CHECK (busy.AvailableAt (8, 30, 30 * MIN));
}

// Un créneau réservé dont la fin n'est pas renseignée (créneau créé par
// Piste::CreateSlot avant AddJob) est ignoré comme s'il n'occupait rien :
// GetLatestDate (from, nullptr) renvoie `from`.
TEST (referee_booked_on_open_ended_slot_is_still_busy)
{
  EnlistedReferee *referee = MakeReferee ();
  GDateTime       *start   = At (9);
  Slot            *booked  = new Slot (nullptr, start, nullptr, 30 * MIN);
  Slot            *wanted  = MakeSlot (9, 0, 30 * MIN);

  referee->AddSlot (booked);

  KNOWN_BUG (referee->IsAvailableFor (wanted, 30 * MIN) == FALSE);

  g_date_time_unref (start);
  wanted->Release ();
  booked->Release ();
  referee->Release ();
}

TEST (referee_workload_follows_booked_minutes)
{
  EnlistedReferee *referee = MakeReferee ();
  Slot            *a       = MakeSlot (9,  0, 30 * MIN);
  Slot            *b       = MakeSlot (10, 0, 45 * MIN);

  CHECK (referee->GetWorkload () == 0);

  referee->AddSlot (a);
  referee->AddSlot (b);
  CHECK (referee->GetWorkload () == 75);

  referee->OnRemovedFromSlot (a);
  CHECK (referee->GetWorkload () == 45);

  referee->OnRemovedFromSlot (b);
  CHECK (referee->GetWorkload () == 0);

  referee->Release ();
  a->Release ();
  b->Release ();
}

// Slot::RemoveReferee appelle OnRemovedFromSlot une fois PAR JOB du créneau.
// OnRemovedFromSlot n'est pas idempotent : un second appel retire une seconde
// fois la durée du créneau (Slot::RemoveReferee ne peut pas être exercé ici
// sans Piste, on caractérise donc l'effet sur l'arbitre).
TEST (referee_workload_survives_repeated_removal)
{
  EnlistedReferee *referee = MakeReferee ();
  Slot            *a       = MakeSlot (9,  0, 30 * MIN);
  Slot            *b       = MakeSlot (10, 0, 30 * MIN);

  referee->AddSlot (a);
  referee->AddSlot (b);

  referee->OnRemovedFromSlot (a);
  referee->OnRemovedFromSlot (a);

  KNOWN_BUG (referee->GetWorkload () == 30);

  referee->Release ();
  a->Release ();
  b->Release ();
}

TEST (referee_workload_rate_is_a_percentage_of_total)
{
  EnlistedReferee     *referee = MakeReferee ();
  Slot                *a       = MakeSlot (9, 0, 30 * MIN);
  Player::AttributeId  rate_id ("workload_rate");

  referee->AddSlot (a);
  referee->SetAllRefereWorkload (120);

  CHECK (referee->GetAttribute (&rate_id)->GetUIntValue () == 25);

  referee->SetAllRefereWorkload (0);
  CHECK (referee->GetAttribute (&rate_id)->GetUIntValue () == 0);

  referee->Release ();
  a->Release ();
}
