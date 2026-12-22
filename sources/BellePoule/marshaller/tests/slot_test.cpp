// Caractérisation de Slot::GetFreeSlots / Slot::GetFreeSlot (piste == nullptr).

#include <glib.h>

#include "util/object.hpp"
#include "slot.hpp"

#include "harness.hpp"

using namespace Marshaller;

namespace
{
  const GTimeSpan MIN = G_TIME_SPAN_MINUTE;

  GDateTime *At (int hour, int minute = 0)
  {
    return g_date_time_new_utc (2024, 1, 1, hour, minute, 0);
  }

  // Créneau occupé [from, to[
  Slot *Booked (int from_h, int to_h)
  {
    GDateTime *start = At (from_h);
    GDateTime *end   = At (to_h);
    Slot      *slot  = new Slot (nullptr, start, end, (to_h - from_h) * 60 * MIN);

    g_date_time_unref (start);
    g_date_time_unref (end);
    return slot;
  }

  guint Count (GList *slots)
  {
    return g_list_length (slots);
  }

  gboolean StartsAt (GList *slots, guint index, int hour, int minute = 0)
  {
    Slot      *slot = (Slot *) g_list_nth_data (slots, index);
    GDateTime *when = At (hour, minute);
    gboolean   same = slot && g_date_time_compare (slot->GetStartTime (), when) == 0;

    g_date_time_unref (when);
    return same;
  }
}

TEST (free_slots_without_booking_is_open_ended)
{
  GDateTime *from  = At (8);
  GList     *slots = Slot::GetFreeSlots (nullptr, nullptr, from, 30 * MIN);

  CHECK (Count (slots) == 1);
  CHECK (StartsAt (slots, 0, 8));
  CHECK (((Slot *) slots->data)->GetEndTime () == nullptr);

  FreeFullGList (Slot, slots);
  g_list_free (slots);
  g_date_time_unref (from);
}

TEST (free_slots_lists_before_between_and_after)
{
  GDateTime *from = At (8);
  Slot      *a    = Booked (9, 10);
  Slot      *b    = Booked (11, 12);
  GList     *busy = g_list_append (g_list_append (nullptr, a), b);
  GList     *slots = Slot::GetFreeSlots (nullptr, busy, from, 60 * MIN);

  CHECK (Count (slots) == 3);
  CHECK (StartsAt (slots, 0, 8));    // avant A
  CHECK (StartsAt (slots, 1, 10));   // entre A et B
  CHECK (StartsAt (slots, 2, 12));   // après B

  FreeFullGList (Slot, slots);
  g_list_free (slots);
  g_list_free (busy);
  a->Release ();
  b->Release ();
  g_date_time_unref (from);
}

TEST (free_slots_ignores_gap_that_is_too_short)
{
  GDateTime *from = At (8);
  Slot      *a    = Booked (9, 10);
  Slot      *b    = Booked (11, 12);
  GList     *busy = g_list_append (g_list_append (nullptr, a), b);
  GList     *slots = Slot::GetFreeSlots (nullptr, busy, from, 90 * MIN);

  // 8h00 + 1h30 dépasse le début de A (9h00) : pas de créneau "avant".
  // Le trou de 10h à 11h est trop court pour 1h30 : seul reste "après B".
  CHECK (Count (slots) == 1);
  CHECK (StartsAt (slots, 0, 12));

  FreeFullGList (Slot, slots);
  g_list_free (slots);
  g_list_free (busy);
  a->Release ();
  b->Release ();
  g_date_time_unref (from);
}

TEST (get_free_slot_requires_exact_start)
{
  GDateTime *from = At (9, 30);
  Slot      *a    = Booked (9, 10);
  GList     *busy = g_list_append (nullptr, a);

  // 9h30 est dans le créneau occupé : le premier trou libre commence à 10h
  CHECK (Slot::GetFreeSlot (nullptr, busy, from, 30 * MIN) == nullptr);

  g_list_free (busy);
  a->Release ();
  g_date_time_unref (from);
}

// duration == 0 signifie "tout le trou". La durée est alors calculée avec
// next->end - current->start au lieu de next->start - current->end, puis
// conservée pour les trous suivants.
TEST (free_slots_with_zero_duration_reports_every_gap)
{
  GDateTime *from = At (8);
  Slot      *a    = Booked (9, 10);
  Slot      *b    = Booked (11, 12);
  Slot      *c    = Booked (13, 14);
  GList     *busy = g_list_append (g_list_append (g_list_append (nullptr, a), b), c);
  GList     *slots = Slot::GetFreeSlots (nullptr, busy, from, 0);

  // Attendu : avant A, A-B, B-C, après C
  KNOWN_BUG (Count (slots) == 4);

  FreeFullGList (Slot, slots);
  g_list_free (slots);
  g_list_free (busy);
  a->Release ();
  b->Release ();
  c->Release ();
  g_date_time_unref (from);
}
