#pragma once

#include <cstdio>
#include <vector>

// Harnais minimal pour tests de caractérisation.
//
//   CHECK (expr)      : comportement attendu, doit être vrai.
//   KNOWN_BUG (expr)  : comportement CORRECT attendu mais que le code actuel ne
//                       fournit pas (XFAIL). Si l'expression devient vraie
//                       (bug corrigé), le test échoue pour rappeler de convertir
//                       le KNOWN_BUG en CHECK.
namespace Harness
{
  struct Test
  {
    const char *name;
    void      (*run) ();
  };

  inline std::vector<Test> &Registry ()
  {
    static std::vector<Test> registry;
    return registry;
  }

  struct Registrar
  {
    Registrar (const char *name, void (*run) ())
    {
      Registry ().push_back ({name, run});
    }
  };

  struct Counters
  {
    int passed;
    int failed;
    int known_bugs;
  };

  inline Counters &Stats ()
  {
    static Counters counters = {0, 0, 0};
    return counters;
  }

  inline void Report (bool        ok,
                      bool        known_bug,
                      const char *expr,
                      const char *file,
                      int         line)
  {
    if (known_bug)
    {
      if (ok)
      {
        Stats ().failed++;
        printf ("    XPASS %s:%d  %s  (bug corrigé ? remplacer KNOWN_BUG par CHECK)\n", file, line, expr);
      }
      else
      {
        Stats ().known_bugs++;
        printf ("    XFAIL %s:%d  %s\n", file, line, expr);
      }
    }
    else if (ok)
    {
      Stats ().passed++;
    }
    else
    {
      Stats ().failed++;
      printf ("    FAIL  %s:%d  %s\n", file, line, expr);
    }
  }

  inline int RunAll ()
  {
    for (const Test &test : Registry ())
    {
      printf ("[ RUN ] %s\n", test.name);
      test.run ();
    }

    printf ("\n%d ok, %d échec(s), %d bug(s) connu(s)\n",
            Stats ().passed,
            Stats ().failed,
            Stats ().known_bugs);

    return Stats ().failed == 0 ? 0 : 1;
  }
}

#define TEST(_name_)                                                      \
  static void _name_ ();                                                  \
  static Harness::Registrar _name_##_registrar (#_name_, _name_);         \
  static void _name_ ()

#define CHECK(_expr_)      Harness::Report ((_expr_), false, #_expr_, __FILE__, __LINE__)
#define KNOWN_BUG(_expr_)  Harness::Report ((_expr_), true,  #_expr_, __FILE__, __LINE__)
