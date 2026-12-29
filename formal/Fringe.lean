import Std
namespace A008781
def fold (m x : Int) := min x (m-x)
def charge (m d c : Int) := 3*m*(d*d-c)+d^3-d

theorem folded (m x y : Int)
    :
    (fold m x - fold m y).natAbs ≤ (x+y-m).natAbs := by
  unfold fold
  omega

theorem edge (m d c : Int) (hm : 1 ≤ m) (hd : -m ≤ d)
    (hc : c ≤ (d.natAbs : Int)) : 0 ≤ charge m d c := by
  unfold charge
  by_cases h : 0 ≤ d
  · by_cases z : d = 0
    · subst d
      have := Int.mul_nonneg (show 0 ≤ 3*m by omega) (show 0 ≤ -c by omega)
      grind
    have h1 := Int.mul_nonneg h (show 0 ≤ d-1 by omega)
    have h2 := Int.mul_nonneg (show 0 ≤ 3*m+d+1 by omega) h1
    have h3 := Int.mul_nonneg (show 0 ≤ 3*m by omega) (show 0 ≤ d-c by omega)
    grind
  · have h1 := Int.mul_nonneg_of_nonpos_of_nonpos (show d ≤ 0 by omega) (show d+1 ≤ 0 by omega)
    have h2 := Int.mul_nonneg (show 0 ≤ 3*m+d-1 by omega) h1
    have h3 := Int.mul_nonneg (show 0 ≤ 3*m by omega) (show 0 ≤ -d-c by omega)
    grind

theorem expand (m d c : Int) :
    charge m d c + 3*m*c = (m+d)^3-m^3-(3*m^2+1)*d := by
  unfold charge
  grind

def twice (x y : Int) := x*y*(x+y)
def gain (m x y : Int) := twice m x + twice m y - twice x y

theorem step (m x y : Int) :
    gain m (x+1) y - gain m x y = (m-y)*(m+y+2*x+1) := by
  unfold gain twice
  grind

theorem gap (m : Int) (h : 6 ≤ m) :
    16 < gain m (m-2) (m-1) - gain m (m-3) (m-1) := by
  unfold gain twice
  grind
end A008781
#print axioms A008781.folded
#print axioms A008781.edge
#print axioms A008781.expand
#print axioms A008781.step
#print axioms A008781.gap

namespace A008781
-- Tuples are (edge deviation, distance between folded levels).
theorem account (m : Int) (xs : List (Int × Int)) :
    (xs.map (fun p => charge m p.1 p.2)).sum +
    3*m*(xs.map Prod.snd).sum =
    (xs.map (fun p => (m+p.1)^3)).sum -
    (xs.length : Int)*m^3 - (3*m^2+1)*(xs.map Prod.fst).sum := by
  induction xs with
  | nil => simp
  | cons p xs ih =>
    simp only [List.map_cons, List.sum_cons, List.length_cons, Int.natCast_add,
      Int.natCast_one]
    have eq := expand m p.1 p.2
    grind

theorem certificate (m h S U L : Int) (xs : List (Int × Int))
    (balanced : (xs.map Prod.fst).sum = 0)
    (score : (xs.map (fun p => (m+p.1)^3)).sum = S)
    (normalize : S - (xs.length : Int)*m^3 - 6*m*h = 6*(U-L)) :
    (xs.map (fun p => charge m p.1 p.2)).sum +
    3*m*((xs.map Prod.snd).sum - 2*h) = 6*(U-L) := by
  have eq := account m xs
  rw [balanced, score] at eq
  grind

theorem prune (paid remaining W U L : Int) (future : 0 ≤ remaining)
    (total : paid + remaining = 6*(U-L)) (limit : 6*W ≤ paid) :
    L+W ≤ U := by omega
end A008781
#print axioms A008781.account
#print axioms A008781.certificate
#print axioms A008781.prune
