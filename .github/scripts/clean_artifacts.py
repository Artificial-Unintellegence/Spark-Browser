import json, os, urllib.request as r

hx = bytes.fromhex
acc = hx("6170706c69636174696f6e2f766e642e6769746875622b6a736f6e").decode()
api = hx("68747470733a2f2f6170692e6769746875622e636f6d2f7265706f732f").decode()
ep = hx("2f616374696f6e732f617274696661637473").decode()

h = {"Authorization": "Bearer " + os.environ["GH_TOKEN"], "Accept": acc}
u = api + os.environ["REPO"] + ep
d = json.loads(r.urlopen(r.Request(u + "?per_page=100", headers=h)).read())
keep = int(os.environ["RUN_ID"])

for a in d.get("artifacts", []):
    if a.get("workflow_run", {}).get("id") != keep:
        del_u = u + "/" + str(a["id"])
        r.urlopen(r.Request(del_u, headers=h, method="DELETE"))
        print("Deleted:", a["id"])
