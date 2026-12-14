# SPDX-FileCopyrightText: VanstySanic
# SPDX-License-Identifier: MIT

import copy
from pathlib import Path
import sys
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from veroscript_qualification import bind_qualification, verify_qualification, target_qualification


class QualificationTests(unittest.TestCase):
	def setUp(self):
		self.refs=[{'manifest':'Runtime/linux-arm64/0.1.1/release-manifest.json','sha256':'a'*64}]
		self.record={'checks':{'build':{'status':'passed','reason':'Real compiler/linker outputs validated'},'target-runtime':{'status':'not-run','reason':'No native ARM64 device'}}}

	def test_unaccepted_payload_can_be_distributed_without_becoming_qualified(self):
		value=bind_qualification(self.record,self.refs)
		self.assertEqual(value['status'],'not-run')
		self.assertEqual(verify_qualification(value,self.refs),'not-run')
		self.assertEqual(target_qualification({'Runtime':{'manifests':self.refs,'qualification':value}},True),{'qualificationStatus':'not-run','qualified':False})

	def test_failed_runtime_is_preserved(self):
		self.record['checks']['target-runtime']['status']='failed'
		self.assertEqual(bind_qualification(self.record,self.refs)['status'],'failed')

	def test_current_release_requires_a_bound_target_but_legacy_receipts_remain_readable(self):
		target = 'linux-arm64'
		legacy = [{**self.refs[0], 'version': '0.3.1'}]
		current = [{**self.refs[0], 'version': '0.4.1'}]
		self.record['checks']['target-runtime']['status'] = 'passed'
		self.assertEqual(verify_qualification(bind_qualification(self.record, legacy), legacy, target=target), 'passed')
		with self.assertRaisesRegex(ValueError, 'must explicitly identify its target'):
			verify_qualification(bind_qualification(self.record, current), current, target=target)
		bound = bind_qualification(self.record, current, target=target)
		self.assertEqual(verify_qualification(bound, current, target=target), 'passed')
		with self.assertRaisesRegex(ValueError, 'different target'):
			verify_qualification(bound, current, target='linux-x64')

	def test_missing_acceptance_is_not_inferred_as_passed(self):
		self.assertEqual(verify_qualification(None,self.refs),'not-recorded')
		self.record['checks'].pop('target-runtime')
		with self.assertRaises(ValueError):
			bind_qualification(self.record,self.refs)

	def test_failed_or_missing_real_build_is_rejected(self):
		for status in ('failed','not-run','not-applicable'):
			self.record['checks']['build']['status']=status
			with self.assertRaises(ValueError):
				bind_qualification(self.record,self.refs)

	def test_different_artifact_references_invalidate_acceptance(self):
		value=bind_qualification(self.record,self.refs)
		changed=copy.deepcopy(self.refs)
		changed[0]['sha256']='b'*64
		with self.assertRaises(ValueError):
			verify_qualification(value,changed)

	def test_inventory_and_rollup_cannot_be_forged(self):
		value=bind_qualification(self.record,self.refs)
		value['status']='passed'
		with self.assertRaises(ValueError):
			verify_qualification(value,self.refs)

	def test_complete_inventory_is_required_for_qualified_target(self):
		self.record['checks']['target-runtime']['status']='passed'
		value=bind_qualification(self.record,self.refs)
		entries={'Runtime':{'manifests':self.refs,'qualification':value}}
		self.assertFalse(target_qualification(entries,False)['qualified'])
		self.assertTrue(target_qualification(entries,True)['qualified'])

	def test_invalid_evidence_and_check_types_raise_validation_errors(self):
		for evidence in (None,True,'short'):
			self.record['checks']['build']['evidenceSha256']=evidence
			with self.assertRaises(ValueError):
				bind_qualification(self.record,self.refs)

	def test_rel03_rejects_not_applicable_on_executable_targets(self):
		from veroscript_qualification import update_index_qualifications
		na_record = {'checks': {
			'build': {'status': 'passed', 'reason': 'Cross-built'},
			'target-runtime': {'status': 'not-applicable', 'reason': 'Cross-built without device'},
		}}
		for target, business in (('win-arm64', 'Runtime'), ('linux-arm64', 'Runtime'), ('ios', 'iOS'), ('android', 'Android')):
			refs = [{'manifest': f'{business}/{target}/0.5.1/release-manifest.json', 'sha256': 'a' * 64, 'version': '0.5.1'}]
			bound = bind_qualification(na_record, refs, target=target)
			with self.assertRaisesRegex(ValueError, 'use not-run'):
				verify_qualification(bound, refs, target=target, business=business)
			with self.assertRaisesRegex(ValueError, 'use not-run'):
				target_qualification({business: {'manifests': refs, 'qualification': bound}}, True, target=target)
			index = {'target': target, 'businesses': {business: {'version': '0.5.1', 'manifests': refs}}}
			with self.assertRaisesRegex(ValueError, 'use not-run'):
				update_index_qualifications(index, {}, updates={business: na_record})

	def test_rel03_allows_not_run_on_executable_and_not_applicable_on_resources_or_any(self):
		na_record = {'checks': {
			'build': {'status': 'passed', 'reason': 'Docs staged'},
			'target-runtime': {'status': 'not-applicable', 'reason': 'No executable target payload'},
		}}
		res_refs = [{'manifest': 'Resources/any/0.5.1/release-manifest.json', 'sha256': 'a' * 64, 'version': '0.5.1'}]
		bound_res = bind_qualification(na_record, res_refs, target='win-arm64')
		self.assertEqual(verify_qualification(bound_res, res_refs, target='win-arm64', business='Resources'), 'passed')
		self.assertEqual(target_qualification({'Resources': {'manifests': res_refs, 'qualification': bound_res}}, True, target='win-arm64'),
			{'qualificationStatus': 'passed', 'qualified': True})
		any_refs = [{'manifest': 'Extensions/Language/Rust/any/0.5.1/release-manifest.json', 'sha256': 'a' * 64, 'version': '0.5.1'}]
		bound_any = bind_qualification(na_record, any_refs, target='any')
		self.assertEqual(verify_qualification(bound_any, any_refs, target='any', business='Rust'), 'passed')

		not_run_refs = [{'manifest': 'Runtime/win-arm64/0.5.1/release-manifest.json', 'sha256': 'a' * 64, 'version': '0.5.1'}]
		bound_nr = bind_qualification(self.record, not_run_refs, target='win-arm64')
		self.assertEqual(target_qualification({'Runtime': {'manifests': not_run_refs, 'qualification': bound_nr}}, True, target='win-arm64'),
			{'qualificationStatus': 'not-run', 'qualified': False})

	def test_rel03_locked_target_businesses_includes_optional_and_rejects_unsupported(self):
		from veroscript_products import locked_target_businesses
		win_default = locked_target_businesses('win-x64')
		self.assertNotIn('Java', win_default)
		win_locked = locked_target_businesses('win-x64', extra_businesses=('Java', 'Rust'))
		self.assertIn('Java', win_locked)
		self.assertIn('Rust', win_locked)
		win_all = locked_target_businesses('win-x64', include_optional=True)
		self.assertIn('TypeScript', win_all)
		android_locked = locked_target_businesses('android', extra_businesses=('Gui', 'RmlUi', 'Lua'))
		self.assertIn('Gui', android_locked)
		self.assertIn('Lua', android_locked)
		with self.assertRaisesRegex(ValueError, 'not supported'):
			locked_target_businesses('ios', extra_businesses=('Jit',))
		with self.assertRaisesRegex(ValueError, 'not supported'):
			locked_target_businesses('android', extra_businesses=('Java',))

	def test_standard_optional_businesses_distinguishes_desktop_and_mobile(self):
		from veroscript_products import (
			LANGUAGE_DISTRIBUTIONS, MEDIA_BROWSER_BUSINESSES, MOBILE_LANGUAGE_BUSINESSES,
			MOBILE_SDK_MODULE_BUSINESSES, locked_target_businesses, standard_optional_businesses,
		)
		win_all = locked_target_businesses('win-x64', include_optional=True)
		self.assertEqual(len(win_all), 46)
		self.assertTrue(set(LANGUAGE_DISTRIBUTIONS).issubset(win_all))
		self.assertTrue(set(MEDIA_BROWSER_BUSINESSES).issubset(win_all))

		android_all = locked_target_businesses('android', include_optional=True)
		self.assertEqual(len(android_all), 13)
		self.assertEqual(set(standard_optional_businesses('android')), {*MOBILE_LANGUAGE_BUSINESSES, 'Jit'})
		self.assertIn('Jit', android_all)
		self.assertTrue(set(MOBILE_LANGUAGE_BUSINESSES).issubset(android_all))
		for desktop_only in (*MEDIA_BROWSER_BUSINESSES, 'Java', 'VSCode'):
			self.assertNotIn(desktop_only, android_all)
		for opt_in_native in MOBILE_SDK_MODULE_BUSINESSES:
			self.assertNotIn(opt_in_native, android_all)

		ios_all = locked_target_businesses('ios', include_optional=True)
		self.assertEqual(len(ios_all), 12)
		self.assertEqual(set(standard_optional_businesses('ios')), set(MOBILE_LANGUAGE_BUSINESSES))
		self.assertNotIn('Jit', ios_all)
		for opt_in_native in MOBILE_SDK_MODULE_BUSINESSES:
			self.assertNotIn(opt_in_native, ios_all)

		# Opt-in mobile native C++ module SDKs remain explicitly lockable via extra_businesses.
		android_plus_gui = locked_target_businesses('android', include_optional=True, extra_businesses=('Gui', 'RmlUi'))
		self.assertIn('Gui', android_plus_gui)
		self.assertIn('RmlUi', android_plus_gui)


if __name__=='__main__':
	unittest.main()
