#include <cstdio>
#include <gtk/gtk.h>

#include "util/attribute_desc.hpp"
#include "util/global.hpp"

#include "harness.hpp"

// Seuls les attributs dont dépend le code testé sont déclarés
// (voir Application::Prepare pour la déclaration complète).
static void DeclareAttributes ()
{
  AttributeDesc::Declare (G_TYPE_STRING,  "name",          "Nom",       (gchar *) "last name");
  AttributeDesc::Declare (G_TYPE_BOOLEAN, "exported",      "Exporte",   (gchar *) "exported");
  AttributeDesc::Declare (G_TYPE_STRING,  "global_status", "Statut",    (gchar *) "status");
  AttributeDesc::Declare (G_TYPE_UINT,    "ranking",       "Ranking",   (gchar *) "ranking");
  AttributeDesc::Declare (G_TYPE_STRING,  "connection",    "Connexion", (gchar *) "connection");
  AttributeDesc::Declare (G_TYPE_BOOLEAN, "attending",     "Presence",  (gchar *) "presence");
  AttributeDesc::Declare (G_TYPE_STRING,  "club",          "Club",      (gchar *) "club");
  AttributeDesc::Declare (G_TYPE_STRING,  "league",        "Ligue",     (gchar *) "league");
  AttributeDesc::Declare (G_TYPE_UINT,    "workload_rate", "Activite",  (gchar *) "rate");
}

int main (int argc, char **argv)
{
  setvbuf (stdout, nullptr, _IONBF, 0);

  gtk_init (&argc, &argv);
  Global::_share_dir = g_strdup (BP_TEST_SHARE_DIR);
  DeclareAttributes ();

  return Harness::RunAll ();
}
